/// Vishwamitra Vedh astronomy and Jyotish engine for Dart and Flutter.
///
/// Load the data pack once, then call any engine function. Every C function
/// `vv_<name>` is a top-level function in lower camel case
/// (`vv_next_station` → `nextStation`); constants drop the `VV_` prefix.
/// All outputs of a call come back in one `List<double>` (a position is
/// longitude, latitude, distance); `null` means no event in the interval;
/// errors throw [VedhException].
///
/// ```dart
/// import 'package:vishwamitra_vedh/vishwamitra_vedh.dart' as vv;
///
/// vv.loadDataBytes(bytes);  // e.g. from rootBundle.load('assets/....vvd')
/// final jd = vv.julday(2000, 1, 1, 12.0, vv.GREGORIAN_CALENDAR)![0];
/// final mars = vv.position(jd, vv.MARS)!;
/// ```
library;

import 'dart:ffi';
import 'dart:typed_data';

import 'package:ffi/ffi.dart';

import 'src/common.dart';

export 'src/api.g.dart';
export 'src/common.dart';

const _asset = 'package:vishwamitra_vedh/vishwamitra_vedh.dart';

@Native<Int32 Function(Pointer<Utf8>)>(symbol: 'vv_load_data', assetId: _asset)
external int _loadData(Pointer<Utf8> path);

@Native<Int32 Function(Pointer<Uint8>, Size)>(symbol: 'vv_load_data_memory', assetId: _asset)
external int _loadDataMemory(Pointer<Uint8> data, int size);

@Native<Void Function()>(symbol: 'vv_unload_data', assetId: _asset)
external void _unloadData();

Pointer<Uint8>? _pack;

/// Loads the data pack from a file (memory-mapped where available).
void loadData(String path) {
  final native = path.toNativeUtf8();
  try {
    final status = _loadData(native);
    if (status != 0) throw VedhException('vv_load_data', status);
    final previous = _pack;
    _pack = null;
    if (previous != null) malloc.free(previous);
  } finally {
    malloc.free(native);
  }
}

/// Loads the data pack from bytes, for example a Flutter asset. The bytes
/// are copied into native memory that stays allocated while in use.
void loadDataBytes(Uint8List bytes) {
  final copy = malloc<Uint8>(bytes.length);
  copy.asTypedList(bytes.length).setAll(0, bytes);
  final status = _loadDataMemory(copy, bytes.length);
  if (status != 0) {
    malloc.free(copy);
    throw VedhException('vv_load_data_memory', status);
  }
  final previous = _pack;
  _pack = copy;
  if (previous != null) malloc.free(previous);
}

/// Releases the loaded data pack.
void unloadData() {
  _unloadData();
  final previous = _pack;
  _pack = null;
  if (previous != null) malloc.free(previous);
}
