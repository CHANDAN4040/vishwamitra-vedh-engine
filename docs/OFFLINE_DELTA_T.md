# Offline TT − UT1 (seconds)

Model 2 is the default. Fixed thread/process values and a loaded EOP table in
range take precedence. Models 0 and 1 retain the original Espenak–Meeus
and SMH behavior. No runtime download or separate pack is needed.

The 2027-01-02 snapshot linearly interpolates by MJD between these USNO rows.

* [Monthly observations](https://maia.usno.navy.mil/ser7/deltat.data)
  from January 1999 to October 2026. The historical 0.1 s allowance is
  a model estimate, not a published error for each monthly row.
* [Daily Bulletin A](https://maia.usno.navy.mil/ser7/finals2000A.daily)
  from October 4, 2026 through April 2, 2027. TT − UT1 is
  32.184 + 37 − (UT1 − UTC) for this specific interval. The last observed
  row is January 1, 2027. The following rows are forecasts.
* [Quarterly predictions](https://maia.usno.navy.mil/ser7/deltat.preds)
  from MJD 61588 through 63871. These longer forecasts may be older
  than Bulletin A. Daily and quarterly errors are interpolated source
  estimates and do not include interpolation or model transition error.

The engine blends from Espenak–Meeus over the preceding 365 days and
back to it by 2050-01-01 using smoothstep weights. These bridges are
estimates, not observations. Outside the table the legacy uncertainty
model applies. The built-in table counts as a model for vv_calc_ex.
Use vv_uncertainty_ex for observation versus prediction flags.

To refresh, download all three files from the links above. Check the leap
second interval, update the generator guard and regression fixtures, then run

    python3 tools/generate_offline_delta_t.py deltat.data finals2000A.daily deltat.preds > src/offline_delta_t.h.tmp
    mv src/offline_delta_t.h.tmp src/offline_delta_t.h

Review the joins and run the full test suite before committing the snapshot.
