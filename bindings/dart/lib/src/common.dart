/// A Vishwamitra Vedh call returned an error status.
class VedhException implements Exception {
  VedhException(this.function, this.status);

  final String function;
  final int status;

  @override
  String toString() => switch (status) {
    -1 => '$function: invalid input or outside the data range',
    -3 => '$function: houses undefined at this latitude',
    _ => '$function returned $status',
  };
}
