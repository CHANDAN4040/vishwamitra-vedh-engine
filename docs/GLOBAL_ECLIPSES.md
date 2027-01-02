# Global solar eclipse validation, 1550–2649

The global search projects the WGS84 ellipsoid onto the plane perpendicular
to the shadow axis. The projected radius in the direction of the shadow
centre approximates the limb for grazing contacts. The near intersection
of the axis with the ellipsoid determines the sign of the inner cone.
Global classification uses rounded mean solar and lunar radii of 696000
and 1738 km, respectively, including at both ends of the central track.
Site-specific contact calculations retain their own radii and limb profiles.
An eclipse type close to a transition depends on these conventions.

With the default precision pack, all 2611 types agreed with Swiss Ephemeris
2.10.03 (Moshier, global search, comparing P/T/A/H only). The previous
six disagreements and seven extra penumbral events have regression tests.
These counts do not measure contact-time accuracy.

Run tools/check_global_eclipses.py with the built library, pack and twelve
[NASA catalog pages](https://eclipse.gsfc.nasa.gov/SEcat5/SEcatalog.html).
The independent chronological scan pairs events within 12 hours of catalog
maximum, allowing for different Delta T predictions. It found all 2611
events in order and 2594 matching types. The remaining differences are
listed in proleptic Gregorian dates at engine maximum UT. T means total,
A annular, H hybrid and P partial. The NASA A+ subtype is grouped with A.

```text
1564-06-18 engine T NASA H
1573-01-13 engine T NASA H
1582-01-04 engine H NASA A
1703-01-17 engine T NASA H
1704-11-27 engine H NASA A
1822-02-21 engine H NASA A
1825-12-09 engine T NASA H
1840-03-04 engine H NASA A
1858-03-15 engine H NASA A
1876-03-25 engine H NASA A
1927-01-03 engine H NASA A
1948-05-09 engine H NASA A
2146-03-12 engine H NASA A
2172-10-17 engine T NASA H
2191-04-23 engine H NASA A
2386-04-29 engine T NASA H
2485-12-07 engine P NASA A
```
