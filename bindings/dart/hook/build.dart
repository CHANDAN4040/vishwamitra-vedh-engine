import 'dart:io';

import 'package:hooks/hooks.dart';
import 'package:native_toolchain_c/native_toolchain_c.dart';

/// Builds the engine as a native code asset. Inside the Vishwamitra-Vedh
/// repository the C sources are two levels up; a published package carries
/// a copy in native/ (tools/sync_dart_sources.sh).
void main(List<String> arguments) async {
  await build(arguments, (input, output) async {
    final inRepo = input.packageRoot.resolve('../../');
    final engine = File.fromUri(inRepo.resolve('src/ephemeris.c')).existsSync()
        ? inRepo
        : input.packageRoot.resolve('native/');
    const units = ['ephemeris', 'events', 'stars', 'objects', 'sky', 'calendar',
                   'houses', 'orbits', 'astro', 'data', 'calc', 'timecoord',
                   'minor', 'longterm', 'panchang', 'varga', 'dasha', 'shadbala', 'suryasiddhanta', 'satellite', 'festival', 'sha256', 'mutual', 'meteors', 'eop', 'earth', 'uncertainty', 'batch', 'fallback', 'analytic_moon', 'analytic_planets', 'chakra', 'jaimini', 'yogas', 'tajik', 'yoga', 'muhurta_search', 'kp', 'vimshopaka', 'gochar', 'naming', 'json', 'lagnas', 'avastha', 'kalachakra', 'tajik2', 'spk', 'lal_kitab'];
    for (final name in units) {
      output.dependencies.add(engine.resolve('src/$name.c'));
    }
    output.dependencies.add(engine.resolve('include/vishwamitra_vedh.h'));
    output.dependencies.add(engine.resolve('src/internal.h'));
    output.dependencies.add(engine.resolve('src/data_guard.inc'));
    await CBuilder.library(
      name: 'vishwamitra_vedh',
      assetName: 'vishwamitra_vedh.dart',
      sources: [for (final name in units) engine.resolve('src/$name.c').toFilePath()],
      includes: [engine.resolve('include').toFilePath(), engine.resolve('src').toFilePath()],
      libraries: Platform.isWindows ? const [] : Platform.isLinux ? const ['m', 'pthread'] : const ['m'],
    ).run(input: input, output: output);
  });
}
