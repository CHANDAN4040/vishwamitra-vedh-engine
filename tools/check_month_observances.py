"""Offline consistency sweep. Run with shared library and precision pack paths."""
import ctypes as ct
from datetime import date
from pathlib import Path
import sys

D, I = ct.c_double, ct.c_int
ADHIK, KSHAYA = 1, 4
DELHI_LAHIRI = (28.6139, 77.209, 5.5, 1)


def main(library, pack):
    lib = ct.CDLL(str(Path(library).resolve()))
    if lib.vv_load_data(pack.encode()):
        raise ValueError('cannot load pack')
    lib.vv_lunar_month.argtypes = [D, I, D * 12]
    lib.vv_tithi_observance.argtypes = [I] * 6 + [D, D, D, I, D * 8]
    lm, result = (D * 12)(), (D * 8)()
    # Leave room for the adjacent new moons at both pack boundaries.
    jd = date(1550, 2, 1).toordinal() + 1721424.5
    stop = date(2649, 11, 1).toordinal() + 1721424.5
    total = extra = dropped = 0
    while jd < stop:
        if lib.vv_lunar_month(jd, 1, lm) or not lm[2] <= jd < lm[3]:
            raise ValueError(f'invalid lunar month at {jd}')
        total += 1
        if lm[1] or lm[4]:
            if lm[1] and lm[4]:
                raise ValueError('conflicting month flags')
            flag = ADHIK if lm[1] else KSHAYA
            month = int(lm[0] if lm[1] else lm[4])
            extra += flag == ADHIK
            dropped += flag == KSHAYA
            # Check both sides of full moon. A lunation may cross New Year.
            years = {date.fromordinal(int(t - 1721424.5)).year for t in (lm[2] - 1, lm[3] + 1)}
            for tithi, kala in [(5, 1), (29, 5)]:
                for year in sorted(years):
                    status = lib.vv_tithi_observance(year, month, tithi, kala, 0, flag,
                                                      *DELHI_LAHIRI, result)
                    if status == 0 and lm[2] < (result[4] + result[5]) / 2 < lm[3]:
                        break
                else:
                    raise ValueError(f'missing tithi {tithi} in month {month} at {jd}')
        jd = lm[3] + 1
    print(f'{total} lunations, {extra} adhik, {dropped} kshaya, {2 * (extra + dropped)} checks')


if __name__ == '__main__':
    main(*sys.argv[1:])
