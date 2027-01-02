"""Compare every global solar eclipse, 1550–2649, to local NASA catalog pages.

Run: python tools/check_global_eclipses.py LIBRARY PACK DIRECTORY
Save SE1501-1600.html through SE2601-2700.html from
https://eclipse.gsfc.nasa.gov/SEcat5/ in DIRECTORY. No network needed.
"""
import ctypes as ct
from datetime import date
from pathlib import Path
import re
import sys


class Event(ct.Structure):
    _fields_ = [('start', ct.c_double), ('peak', ct.c_double), ('end', ct.c_double),
                ('kind', ct.c_int), ('visible', ct.c_int)]


def catalog(folder):
    for year in range(1501, 2602, 100):
        page = folder / f'SE{year}-{year+99}.html'
        for line in page.read_text(encoding='latin1').splitlines():
            row = re.sub('<[^>]*>', '', line).split()
            if len(row) < 10 or not re.fullmatch(r'\d{5}', row[0]):
                continue
            y = int(row[1])
            if not 1550 <= y <= 2649:
                continue
            month = 'Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec'.split().index(row[2]) + 1
            day = date(y, month, int(row[3]))
            # NASA uses Julian civil dates before the Gregorian reform.
            jd = day.toordinal() + 1721424.5 + (10 if day < date(1582, 10, 15) else 0)
            h, m, s = map(int, row[4].split(':'))
            yield jd + (h * 3600 + m * 60 + s - int(row[5])) / 86400, row[8][0]


def main(library, pack, folder):
    lib = ct.CDLL(str(Path(library).resolve()))
    if lib.vv_load_data(pack.encode()):
        raise ValueError('cannot load data pack')
    lib.vv_next_event.argtypes = [ct.c_int, ct.c_int, ct.c_double, ct.c_double,
                                  ct.c_void_p, ct.POINTER(Event)]
    records = list(catalog(Path(folder)))
    if len(records) != 2611:
        raise ValueError(f'unexpected catalog size {len(records)}')
    # Leave one day for the search padding at both pack edges.
    start = date(1550, 1, 2).toordinal() + 1721424.5
    end = date(2649, 12, 31).toordinal() + 1721424.5
    event = Event()
    differences = 0
    for jd, expected in records:
        if lib.vv_next_event(0, 0, start, end, None, ct.byref(event)) or abs(event.peak - jd) > 0.5:
            raise ValueError(f'missing or extra eclipse near JD {jd}, found {event.peak} after {start}')
        actual = {1: 'P', 2: 'T', 3: 'A', 6: 'H'}[event.kind]
        if actual != expected:
            print(date.fromordinal(int(event.peak - 1721424.5)), 'engine', actual, 'NASA', expected)
            differences += 1
        start = event.end + 1
    if lib.vv_next_event(0, 0, start, end, None, ct.byref(event)) != -2:
        raise ValueError('unexpected event or error after last catalog entry')
    print(len(records), 'events matched by time,', differences, 'type differences')


if __name__ == '__main__':
    main(*sys.argv[1:])
