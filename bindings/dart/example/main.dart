import 'package:vishwamitra_vedh/vishwamitra_vedh.dart' as vv;

void main(List<String> args) {
  vv.loadData(args.isNotEmpty ? args.first : 'vishwamitra-vedh-de440.vvd');
  final jd = vv.julday(2000, 1, 1, 12.0, vv.GREGORIAN_CALENDAR)![0];
  final mars = vv.position(jd, vv.MARS)!;
  final cusps = vv.houses(jd, 28.61, 77.21, vv.PLACIDUS, vv.LAHIRI)!;
  final moon = vv.calc(jd, vv.MOON, vv.FLG_SPEED, vv.TROPICAL)!;
  final utc = vv.utcToJd(2016, 12, 31, 23, 59, 60.5, vv.GREGORIAN_CALENDAR)!;
  final eclipse = vv.eclipseAttributes(vv.LUNAR_ECLIPSE, 2458327.35, double.nan, double.nan)!;
  if (moon[3] < 11 || moon[3] > 16 || (utc[0] - 2457754.500795).abs() > 1e-6 || eclipse[5] != 129) {
    throw StateError('unexpected results: $moon $utc $eclipse');
  }
  print('Vishwamitra Vedh ${vv.version()}: Mars ${mars[0]}, Lagna ${cusps[0]}, '
      'Moon speed ${moon[3]}, Saros ${eclipse[5]}');
}
