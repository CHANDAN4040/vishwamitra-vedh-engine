"""Vishwamitra Vedh astronomy engine for Python.

Every C function vv_<name> is available as vishwamitra_vedh.<name>. Inputs
are passed in C order; outputs come back as the return value (a float, a
tuple, a Position or a list), and None means "no event in the interval".
Errors raise VedhError. The bundled DE440 data pack is loaded on import;
call load_data(path) to use another one.

    >>> import vishwamitra_vedh as vv
    >>> jd = vv.julday(2000, 1, 1, 12.0, vv.GREGORIAN_CALENDAR)
    >>> vv.position(jd, vv.MARS).longitude
"""
import ctypes as ct
import os
import sys
from pathlib import Path

from ._api import CONSTANTS, SIGNATURES, Observer, Position, Struct

__all__ = ['VedhError', 'Position', 'Observer', 'EventResult', 'load_data', 'next_event',
           'event_contacts', 'solar_track_at', 'solar_coverage', 'lunar_visibility',
           'star_catalogue_entry', 'spk_state_files']

HERE = Path(__file__).resolve().parent


class VedhError(ValueError):
    """A Vishwamitra Vedh call returned an error status."""

    def __init__(self, function, status):
        names = {-1: 'invalid input or outside the data range', -3: 'houses undefined here'}
        super().__init__(f'{function}: {names.get(status, status)}')
        self.status = status


class EventResult(Struct):
    _fields_ = [('start', ct.c_double), ('peak', ct.c_double), ('end', ct.c_double),
                ('kind', ct.c_int), ('visible', ct.c_int)]


def _library():
    names = {'win32': 'vishwamitra_vedh.dll', 'darwin': 'libvishwamitra_vedh.dylib'}
    name = names.get(sys.platform, 'libvishwamitra_vedh.so')
    path = os.environ.get('VISHWAMITRA_VEDH_LIBRARY') or str(HERE / name)
    return ct.CDLL(path)


_lib = _library()

for _name, _value in CONSTANTS.items():
    globals()[_name[3:]] = _value
    __all__.append(_name[3:])


def _make(name, restype, params):
    function = getattr(_lib, name)
    function.restype = restype
    function.argtypes = [ct.POINTER(ct.c_double) if p[1] in ('out_array', 'array') else p[2]
                         for p in params]
    inputs = [p for p in params if p[1] == 'in']

    def call(*args):
        if len(args) != len(inputs):
            raise TypeError(f'{name[3:]}() takes {len(inputs)} arguments ({len(args)} given)')
        values, outputs, it = [], [], iter(args)
        for pname, kind, ptype, size in params:
            if kind == 'in':
                value = next(it)
                if ptype is ct.c_char_p and isinstance(value, str):
                    value = value.encode()
                if ptype is not ct.c_char_p and hasattr(ptype, '_type_') and ptype._type_ is Observer:
                    value = ct.byref(Observer(*value)) if value is not None else None
                values.append(value)
            elif kind == 'out_array':
                buffer = (ct.c_double * size)()
                values.append(buffer)
                outputs.append(buffer)
            else:
                target = ptype._type_()
                values.append(ct.byref(target))
                outputs.append(target)
        result = function(*values)
        if restype is ct.c_char_p:
            return result.decode() if result is not None else None
        if restype is None:
            return None
        if not outputs:
            return result
        if result == CONSTANTS['VV_NO_EVENT']:
            return None
        if result < 0:
            raise VedhError(name, result)
        converted = []
        for value in outputs:
            if isinstance(value, ct.Array):
                converted.append(list(value))
            elif isinstance(value, Position):
                converted.append(value)
            elif isinstance(value, ct.c_char_p):
                converted.append(value.value.decode() if value.value else '')
            else:
                converted.append(value.value)
        return converted[0] if len(converted) == 1 else tuple(converted)

    call.__name__ = name[3:]
    call.__doc__ = f'C function {name}(' + ', '.join(p[0] for p in params) + ').'
    return call


for _name, (_restype, _params) in SIGNATURES.items():
    globals()[_name[3:]] = _make(_name, _restype, _params)
    __all__.append(_name[3:])

_lib.vv_spk_state_files.argtypes = [ct.POINTER(ct.c_char_p), ct.c_size_t, ct.c_int,
                                    ct.c_int, ct.c_double, ct.POINTER(ct.c_double)]
_lib.vv_load_data_memory.argtypes = [ct.c_void_p, ct.c_size_t]
_lib.vv_next_event.argtypes = [ct.c_int, ct.c_int, ct.c_double, ct.c_double,
                               ct.POINTER(Observer), ct.POINTER(EventResult)]
_lib.vv_event_contacts.argtypes = [ct.c_int, ct.c_int, ct.c_double, ct.POINTER(Observer),
                                   ct.POINTER(ct.c_double)]
for _grid in (_lib.vv_solar_coverage, _lib.vv_lunar_visibility):
    _grid.argtypes = [ct.c_double, ct.c_int, ct.c_int, ct.POINTER(ct.c_double)]
_lib.vv_solar_track_at.argtypes = [ct.c_double, ct.POINTER(ct.c_double)]
_lib.vv_star_catalogue_entry.argtypes = [ct.c_int, ct.POINTER(ct.c_double), ct.POINTER(ct.c_int),
                                         ct.POINTER(ct.c_char_p)]


def _observer(site):
    return ct.byref(Observer(*site)) if site is not None else None


def load_data(path):
    """Load a data pack (.vvd) file."""
    status = _lib.vv_load_data(str(path).encode())
    if status:
        raise VedhError('vv_load_data', status)


def spk_state_files(paths, target, center, et):
    """Combine ordered SPK paths to return a relative J2000 state, or None."""
    paths = [os.fsencode(path) for path in paths]
    inputs = (ct.c_char_p * len(paths))(*paths)
    out = (ct.c_double * 6)()
    status = _lib.vv_spk_state_files(inputs, len(paths), target, center, et, out)
    if status == CONSTANTS['VV_NO_EVENT']:
        return None
    if status < 0:
        raise VedhError('vv_spk_state_files', status)
    return list(out)


def next_event(event_type, body, start, end, site=None):
    """Next eclipse or transit: an EventResult, or None. site is (lat, lon)."""
    result = EventResult()
    status = _lib.vv_next_event(event_type, body, start, end, _observer(site), ct.byref(result))
    if status == CONSTANTS['VV_NO_EVENT']:
        return None
    if status < 0:
        raise VedhError('vv_next_event', status)
    return result


def event_contacts(event_type, body, peak, site=None):
    out = (ct.c_double * 6)()
    status = _lib.vv_event_contacts(event_type, body, peak, _observer(site), out)
    if status < 0:
        raise VedhError('vv_event_contacts', status)
    return list(out)


def solar_track_at(jd):
    """(kind, [centre lat, lon, left lat, lon, right lat, lon]) of a central eclipse."""
    out = (ct.c_double * 6)()
    status = _lib.vv_solar_track_at(jd, out)
    if status < 0:
        raise VedhError('vv_solar_track_at', status)
    return status, list(out)


def _grid(function, name, jd, columns, rows):
    out = (ct.c_double * (columns * rows))()
    status = function(jd, columns, rows, out)
    if status < 0:
        raise VedhError(name, status)
    return [list(out[r * columns:(r + 1) * columns]) for r in range(rows)]


def solar_coverage(jd, columns, rows):
    return _grid(_lib.vv_solar_coverage, 'vv_solar_coverage', jd, columns, rows)


def lunar_visibility(jd, columns, rows):
    return _grid(_lib.vv_lunar_visibility, 'vv_lunar_visibility', jd, columns, rows)


def star_catalogue_entry(index):
    """(name, ra, dec, pm_ra, pm_dec, magnitude, hr, hip) of catalogue entry index."""
    out, ids, name = (ct.c_double * 5)(), (ct.c_int * 2)(), ct.c_char_p()
    if _lib.vv_star_catalogue_entry(index, out, ids, ct.byref(name)):
        raise VedhError('vv_star_catalogue_entry', -1)
    return (name.value.decode(),) + tuple(out) + tuple(ids)


_pack = HERE / 'vishwamitra-vedh-de440.vvd'
if not os.environ.get('VISHWAMITRA_VEDH_DATA') and _pack.exists():
    load_data(_pack)
