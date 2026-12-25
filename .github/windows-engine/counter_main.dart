// The counter app. It counts up by itself and writes a marker file when the engine reports
// rasterized frames after the count is 5. Semantics starts when an accessibility client asks.
import 'dart:async';
import 'dart:io';

import 'package:flutter/material.dart';
import 'package:flutter/scheduler.dart';

const int _target = 5;

void main() {
  WidgetsFlutterBinding.ensureInitialized();
  runApp(const MaterialApp(home: Counter()));
}

class Counter extends StatefulWidget {
  const Counter({super.key});

  @override
  State<Counter> createState() => _CounterState();
}

class _CounterState extends State<Counter> {
  int _count = 0;

  @override
  void initState() {
    super.initState();
    Timer.periodic(const Duration(milliseconds: 500), (_) {
      setState(() => _count++);
      if (_count == _target) {
        SchedulerBinding.instance.addTimingsCallback(_writeMarker);
      }
    });
  }

  void _writeMarker(List<FrameTiming> timings) {
    SchedulerBinding.instance.removeTimingsCallback(_writeMarker);
    final String? path = Platform.environment['COUNTER_MARKER'];
    if (path != null) {
      File(path).writeAsStringSync('count $_count, Dart ${Platform.version}');
    }
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      appBar: AppBar(title: const Text('Counter')),
      body: Center(child: Text('Count $_count', style: Theme.of(context).textTheme.headlineMedium)),
      floatingActionButton: FloatingActionButton(
        onPressed: () => setState(() => _count++),
        child: const Icon(Icons.add),
      ),
    );
  }
}
