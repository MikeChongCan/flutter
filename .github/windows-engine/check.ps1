# Compares our flutter_windows.dll with the official one, then builds and starts the counter app with ours.
param(
  [Parameter(Mandatory)] [string] $Flutter,
  [Parameter(Mandatory)] [string] $Ours,
  [Parameter(Mandatory)] [ValidateSet('release', 'profile', 'debug')] [string] $Mode,
  [Parameter(Mandatory)] [string] $Out
)
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
New-Item -ItemType Directory -Force $Out | Out-Null

# The Flutter tool keeps the debug files in windows-x64, without a suffix.
$cacheName = if ($Mode -eq 'debug') { 'windows-x64' } else { "windows-x64-$Mode" }
$cache = Join-Path $Flutter "bin\cache\artifacts\engine\$cacheName"

$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -property installationPath
$dumpbin = (Get-ChildItem "$vs\VC\Tools\MSVC\*\bin\Hostx64\x64\dumpbin.exe" | Select-Object -Last 1).FullName
function Get-Exports([string] $dll) {
  # Rows look like: "  12    B 00012340 FlutterDesktopEngineCreate"
  $lines = & $dumpbin /nologo /exports $dll
  $names = @($lines | ForEach-Object { if ($_ -match '^\s+\d+\s+[0-9A-F]+\s+[0-9A-F]{8}\s+(\S+)') { $Matches[1] } })
  # Rows of another form, such as forwarded exports, must not be lost without notice.
  $expected = $lines | ForEach-Object { if ($_ -match '^\s+(\d+) number of names') { [int]$Matches[1] } }
  if ($names.Count -ne $expected) { throw "Read $($names.Count) of $expected exports in $dll" }
  $names | Sort-Object
}
$official = @(Get-Exports "$cache\flutter_windows.dll")
$built = @(Get-Exports "$Ours\flutter_windows.dll")
$official | Out-File "$Out\exports-official.txt"
$built | Out-File "$Out\exports-ours.txt"
if ($official.Count -eq 0) { throw 'Found no exports in the official DLL' }
$difference = Compare-Object $official $built -CaseSensitive
if ($difference) { $difference | Format-Table | Out-String | Write-Host; throw 'The exports differ' }
"- ${Mode}: $($built.Count) exports, same as official; size $((Get-Item "$Ours\flutter_windows.dll").Length) bytes, official $((Get-Item "$cache\flutter_windows.dll").Length)" |
  Tee-Object -Append $env:GITHUB_STEP_SUMMARY

$hash = (Get-FileHash "$Ours\flutter_windows.dll").Hash

# Give the app our DLL the way a real app gets it, but from a local folder. Only this mode is
# under test, so the other two names hold the same file.
$assets = New-Item -ItemType Directory -Force (Join-Path $env:RUNNER_TEMP 'assets')
'', '.profile', '.debug' | ForEach-Object { Copy-Item "$Ours\flutter_windows.dll" "$assets\flutter_windows$_.dll" }

$app = Join-Path $env:RUNNER_TEMP 'counter'
& "$Flutter\bin\flutter.bat" create --platforms=windows --project-name counter $app
Copy-Item "$PSScriptRoot\counter_main.dart" "$app\lib\main.dart" -Force
Copy-Item "$PSScriptRoot\patched_engine.cmake" "$app\windows"
$engine = (Get-Content "$Flutter\bin\internal\engine.version" -Raw).Trim()
$anchor = 'add_subdirectory(${FLUTTER_MANAGED_DIR})'
$cmake = Get-Content "$app\windows\CMakeLists.txt" -Raw
if (-not $cmake.Contains($anchor)) { throw 'The app template changed' }
$cmake.Replace($anchor, @"
$anchor
include(patched_engine.cmake)
use_patched_flutter_engine(
  ENGINE $engine
  URL "file:///$($assets.FullName.Replace('\', '/'))"
  DEBUG $hash
  PROFILE $hash
  RELEASE $hash)
"@) | Set-Content "$app\windows\CMakeLists.txt"
Push-Location $app
& "$Flutter\bin\flutter.bat" build windows "--$Mode"
Pop-Location

$folder = "$app\build\windows\x64\runner\$((Get-Culture).TextInfo.ToTitleCase($Mode))"
if ((Get-FileHash "$folder\flutter_windows.dll").Hash -ne $hash) { throw 'The app did not get our DLL' }

$env:COUNTER_MARKER = "$Out\marker.txt"
$process = Start-Process "$folder\counter.exe" -PassThru
$deadline = (Get-Date).AddSeconds(90)
while (-not (Test-Path $env:COUNTER_MARKER) -and -not $process.HasExited -and (Get-Date) -lt $deadline) { Start-Sleep 1 }

# Read the app through MSAA, like a screen reader. UI Automation is off in Flutter's Windows engine.
# The first request starts the accessibility bridge. The count must then go up, so later updates
# pass through the bridge too.
Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;

// Only the first methods of IAccessible, in the order of oleacc.h.
[ComImport, Guid("618736e0-3c3d-11cf-810c-00aa00389b71"), InterfaceType(ComInterfaceType.InterfaceIsDual)]
public interface IAccessibleStart {
  [PreserveSig] int GetParent([MarshalAs(UnmanagedType.IDispatch)] out object parent);
  [PreserveSig] int GetChildCount(out int count);
  [PreserveSig] int GetChild([MarshalAs(UnmanagedType.Struct)] object id, [MarshalAs(UnmanagedType.IDispatch)] out object child);
  [PreserveSig] int GetName([MarshalAs(UnmanagedType.Struct)] object id, [MarshalAs(UnmanagedType.BStr)] out string name);
}

public static class Msaa {
  [DllImport("user32.dll", CharSet = CharSet.Unicode)]
  static extern IntPtr FindWindowExW(IntPtr parent, IntPtr after, string className, string title);
  [DllImport("oleacc.dll")]
  static extern int AccessibleObjectFromWindow(IntPtr window, uint id, ref Guid iid, [MarshalAs(UnmanagedType.IUnknown)] out object result);
  [DllImport("oleacc.dll")]
  static extern int AccessibleChildren(IAccessibleStart parent, int start, int count,
      [Out, MarshalAs(UnmanagedType.LPArray, SizeParamIndex = 2)] object[] children, out int obtained);

  // The names of all nodes in the Flutter view of this window.
  public static List<string> Names(IntPtr window) {
    IntPtr view = FindWindowExW(window, IntPtr.Zero, "FLUTTERVIEW", null);
    if (view == IntPtr.Zero) throw new Exception("No Flutter view in the window");
    Guid iid = typeof(IAccessibleStart).GUID;
    object root;
    Marshal.ThrowExceptionForHR(AccessibleObjectFromWindow(view, 0xFFFFFFFC, ref iid, out root));  // OBJID_CLIENT
    var names = new List<string>();
    Read((IAccessibleStart)root, names, 0);
    return names;
  }

  static void Read(IAccessibleStart node, List<string> names, int depth) {
    string name;
    if (node.GetName(0, out name) == 0 && !string.IsNullOrEmpty(name)) names.Add(name);
    int count, obtained;
    if (depth > 50 || node.GetChildCount(out count) != 0 || count <= 0) return;
    var children = new object[count];
    if (AccessibleChildren(node, 0, count, children, out obtained) < 0) return;
    for (int i = 0; i < obtained; i++) {
      if (children[i] is IAccessibleStart child) Read(child, names, depth + 1);
    }
  }
}
'@
$names = @(); $readError = $null
function Get-Count {
  $process.Refresh()
  if ($process.HasExited -or $process.MainWindowHandle -eq 0) { return }
  $script:names = [Msaa]::Names($process.MainWindowHandle)
  foreach ($name in $script:names) { if ($name -match '^Count (\d+)$') { return [int]$Matches[1] } }
}
$first = $null; $last = $null
$deadline = (Get-Date).AddSeconds(60)
while (-not $process.HasExited -and (Get-Date) -lt $deadline) {
  try { $count = Get-Count } catch { $count = $null; $readError = $_ }  # A node can go away while we read it.
  if ($null -ne $count) {
    if ($null -eq $first) { $first = $count }
    $last = $count
    if ($last -ge $first + 5) { break }
  }
  Start-Sleep -Milliseconds 500
}

Add-Type -AssemblyName System.Windows.Forms, System.Drawing
$bounds = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
$bitmap = [System.Drawing.Bitmap]::new($bounds.Width, $bounds.Height)
[System.Drawing.Graphics]::FromImage($bitmap).CopyFromScreen($bounds.Location, [System.Drawing.Point]::Empty, $bounds.Size)
$bitmap.Save("$Out\screen.png")

if ($process.HasExited) { throw "The app stopped with code $($process.ExitCode)" }
$process.Kill()
if (-not (Test-Path $env:COUNTER_MARKER)) { throw 'The app drew no frames in 90 seconds' }
if ($null -eq $first -or $last -lt $first + 5) { throw "Accessibility updates did not arrive: first '$first', last '$last', names '$($names -join ''', ''')', last error '$readError'" }
"- ${Mode}: counter app ran: $(Get-Content $env:COUNTER_MARKER); MSAA read counts $first to $last" | Tee-Object -Append $env:GITHUB_STEP_SUMMARY
