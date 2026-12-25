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

if ($env:DLL -eq "official") { $Ours = $cache }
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

# Read the app through UI Automation, like a screen reader. That starts the accessibility bridge in
# the engine. The count must then go up, so later updates pass through the bridge too.
Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes

$process.Refresh()
"DLL $env:DLL; pwsh $($PSVersionTable.PSVersion); window $($process.MainWindowHandle) '$($process.MainWindowTitle)'"
Add-Type -Namespace W -Name U -MemberDefinition '[DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern System.IntPtr FindWindowExW(System.IntPtr p, System.IntPtr a, string c, string n); [DllImport("user32.dll")] public static extern System.IntPtr SendMessageW(System.IntPtr h, uint m, System.IntPtr w, System.IntPtr l);'
$view = [W.U]::FindWindowExW($process.MainWindowHandle, [IntPtr]::Zero, 'FLUTTERVIEW', $null)
"view window $view"
$T = [System.Windows.Automation.Condition]::TrueCondition
function Show($name, $handle) {
  try {
    $e = [System.Windows.Automation.AutomationElement]::FromHandle($handle)
    "[$name] root '$($e.Current.Name)' class '$($e.Current.ClassName)' framework '$($e.Current.FrameworkId)'"
    foreach ($x in $e.FindAll([System.Windows.Automation.TreeScope]::Descendants, $T)) {
      try { "[$name]   $($x.Current.ControlType.ProgrammaticName) name '$($x.Current.Name)' class '$($x.Current.ClassName)'" } catch { "[$name]   element error: $_" }
    }
    $w = [System.Windows.Automation.TreeWalker]::RawViewWalker; $c = $w.GetFirstChild($e); $n = 0
    while ($c -and $n -lt 20) { "[$name] raw child '$($c.Current.Name)' $($c.Current.ClassName)"; $c = $w.GetNextSibling($c); $n++ }
  } catch { "[$name] error: $($_.Exception.GetType().FullName) $($_.Exception.Message)" }
}
foreach ($round in 1, 2, 3) { "--- round $round"; Show main $process.MainWindowHandle; Show view $view; Start-Sleep 3 }
"MSAA answer: $([W.U]::SendMessageW($view, 0x3D, [IntPtr]::Zero, [IntPtr]-4))"
Start-Sleep 2
foreach ($round in 4, 5) { "--- round $round, after an MSAA request"; Show main $process.MainWindowHandle; Show view $view; Start-Sleep 2 }
if ($process.HasExited) { "app stopped: $($process.ExitCode)" }
$process.Kill(); exit 0

Add-Type -AssemblyName System.Windows.Forms, System.Drawing
$bounds = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
$bitmap = [System.Drawing.Bitmap]::new($bounds.Width, $bounds.Height)
[System.Drawing.Graphics]::FromImage($bitmap).CopyFromScreen($bounds.Location, [System.Drawing.Point]::Empty, $bounds.Size)
$bitmap.Save("$Out\screen.png")

if ($process.HasExited) { throw "The app stopped with code $($process.ExitCode)" }
$process.Kill()
if (-not (Test-Path $env:COUNTER_MARKER)) { throw 'The app drew no frames in 90 seconds' }
if ($null -eq $first -or $last -lt $first + 5) { throw "Accessibility updates did not arrive: first '$first', last '$last'" }
"- ${Mode}: counter app ran: $(Get-Content $env:COUNTER_MARKER); UI Automation read counts $first to $last" | Tee-Object -Append $env:GITHUB_STEP_SUMMARY
