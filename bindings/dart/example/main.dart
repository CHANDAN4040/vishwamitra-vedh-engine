import 'dart:io';
import 'dart:typed_data';

import 'package:vishwamitra_vedh/vishwamitra_vedh.dart' as vv;

void main(List<String> args) {
  final pack = args.isNotEmpty ? args.first : 'vishwamitra-vedh-de440.vvd';
  vv.loadData(pack);
  final jd = vv.julday(2000, 1, 1, 12.0, vv.GREGORIAN_CALENDAR)![0];
  final mars = vv.position(jd, vv.MARS)!;
  final cusps = vv.houses(jd, 28.61, 77.21, vv.PLACIDUS, vv.LAHIRI)!;
  final moon = vv.calc(jd, vv.MOON, vv.FLG_SPEED, vv.TROPICAL)!;
  final utc = vv.utcToJd(2016, 12, 31, 23, 59, 60.5, vv.GREGORIAN_CALENDAR)!;
  final eclipse = vv.eclipseAttributes(
    vv.LUNAR_ECLIPSE,
    2458327.35,
    double.nan,
    double.nan,
  )!;
  if (moon[3] < 11 ||
      moon[3] > 16 ||
      (utc[0] - 2457754.500795).abs() > 1e-6 ||
      eclipse[5] != 129) {
    throw StateError('unexpected results: $moon $utc $eclipse');
  }
  if (args.length > 1) checkParity(pack, args[1]);
  print(
    'Vishwamitra Vedh ${vv.version()}: Mars ${mars[0]}, Lagna ${cusps[0]}, '
    'Moon speed ${moon[3]}, Saros ${eclipse[5]}',
  );
}

void checkParity(String pack, String fixture) {
  const jd = 2451545.0;
  const lahiri = vv.LAHIRI;
  final day = vv.julday(2024, 4, 8, 0, vv.GREGORIAN_CALENDAR)![0];
  final span = vv.panchangSpan(2460744.58, vv.LIMB_TITHI, lahiri)!;
  final after = vv.panchangSpan(span[2], vv.LIMB_TITHI, lahiri)!;
  if (span[2] != after[1]) throw StateError('tithi endpoint');
  final series = vv.longitudeSeries(vv.MOON, lahiri, jd, .25, 4)!;
  final days = vv.hinduDays(jd, 28.6139, 77.209, lahiri, 2)!;
  if (series.length != 400 ||
      series.skip(4).any((v) => v != 0) ||
      days.length != 372 ||
      days.skip(24).any((v) => v != 0)) {
    throw StateError('batch padding');
  }
  final batch = vv.positions(jd, lahiri, 1)!;
  final results = {
    'mars_state': vv.calc(
      jd,
      vv.MARS,
      vv.FLG_TRUEPOS | vv.FLG_ICRF | vv.FLG_XYZ | vv.FLG_SPEED,
      vv.TROPICAL,
    )!,
    'tithi_boundary': [span[0], span[2], after[0], after[1]],
    'local_eclipse': vv.nextEventAtSite(
      vv.SOLAR_ECLIPSE,
      vv.MOON,
      day,
      day + 1,
      32.78306,
      -96.80667,
      131,
      0,
    )!,
    'positions_batch': batch,
    'longitude_series': series.take(4).toList(),
    'hindu_days': days.take(24).toList(),
    // An OMM (JSON) through the text satellite API.
    'satellite_omm': vv.satObserve(
      '{"EPOCH":"2008-09-20T12:25:40.104192","MEAN_MOTION":15.72125391,"ECCENTRICITY":0.0006703,"INCLINATION":51.6416,"RA_OF_ASC_NODE":247.4627,"ARG_OF_PERICENTER":130.536,"MEAN_ANOMALY":325.0288,"BSTAR":-1.1606e-05}',
      2454730.1,
      28.6139,
      77.209,
      216,
      1010,
      10,
      1,
    )!.take(12).toList(),
  };
  for (final row in File(fixture).readAsLinesSync()) {
    if (row.startsWith('#')) continue;
    final fields = row.split('\t');
    final values = results[fields[0]]!;
    final tolerance = double.parse(fields[1]);
    if (values.length != fields.length - 2)
      throw StateError('${fields[0]} length');
    for (var i = 0; i < values.length; i++) {
      final error = (values[i] - double.parse(fields[i + 2])).abs();
      if (!(error <= tolerance)) throw StateError('${fields[0]}[$i]: $error');
    }
  }
  vv.loadDataBytes(File(pack).readAsBytesSync());
  final empty = Uint8List(16)..setAll(0, 'VVDATA01'.codeUnits);
  try {
    vv.loadDataBytes(empty);
    throw StateError('empty pack accepted');
  } on vv.VedhException {
    checkBatch(vv.positions(jd, lahiri, 1), batch);
  }
  vv.loadData(pack);
  checkBatch(vv.positions(jd, lahiri, 1), batch);
  vv.unloadData();
  if (vv.dataRange() != null) throw StateError('pack still loaded');
}

void checkBatch(List<double>? got, List<double> expected) {
  if (got == null || got.length != expected.length)
    throw StateError('batch length');
  for (var i = 0; i < got.length; i++) {
    if (got[i] != expected[i]) throw StateError('batch value $i');
  }
}
