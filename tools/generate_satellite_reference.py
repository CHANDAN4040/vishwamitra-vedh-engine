"""Generate tests/satellite_cases.json: TEME states from python-sgp4 2.24
(Vallado's reference SGP4/SDP4, WGS-72, improved mode) for every case of
Vallado's verification file SGP4-VER.TLE, which ships with the package.
Checksums are recomputed so the engine accepts the lines. Requires sgp4.
Never run at app startup.
"""
import json
from pathlib import Path

import sgp4
from sgp4.api import WGS72, Satrec

ROOT = Path(__file__).resolve().parents[1]


def fix(line):
    line = line[:68].ljust(68)
    total = sum(int(c) if c.isdigit() else 1 if c == '-' else 0 for c in line)
    return line + str(total % 10)


def main():
    source = Path(sgp4.__file__).with_name('SGP4-VER.TLE').read_text().splitlines()
    lines = [line for line in source if not line.startswith('#')]
    cases = []
    for i, l1 in enumerate(lines):
        if not l1.startswith('1 '):
            continue
        l2 = lines[i + 1]
        start, stop, step = map(float, l2[69:].split()[:3])
        a, b = fix(l1), fix(l2)
        sat = Satrec.twoline2rv(a, b, WGS72)
        times, t = [], start
        while t <= stop + 1e-9:
            times.append(t)
            t += step
        if times[-1] != stop:
            times.append(stop)
        states = []
        for t in times:
            error, r, v = sat.sgp4_tsince(t)
            states.append([t, error, list(r), list(v)])
        cases.append({'line1': a, 'line2': b, 'states': states})
    path = ROOT / 'tests' / 'satellite_cases.json'
    path.write_text(json.dumps(cases) + '\n')
    print(f'{len(cases)} satellites, {sum(len(c["states"]) for c in cases)} states -> {path}')


if __name__ == '__main__':
    main()
