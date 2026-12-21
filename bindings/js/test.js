import test from 'node:test';
import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import { createVedh } from './index.js';

const vv = await createVedh();

test('calendar and positions', () => {
  const jd = vv.julday(2000, 1, 1, 12, vv.GREGORIAN_CALENDAR);
  assert.equal(jd, 2451545);
  const sun = vv.position(jd, vv.SUN);
  assert.ok(Math.abs(sun.longitude - 280.37) < 0.05);
  assert.equal(vv.houses(jd, 28.6, 77.2, vv.PLACIDUS, vv.LAHIRI).length, 12);
  assert.equal(vv.constellationSymbol?.(0) ?? vv.constellation_symbol(0), 'And');
});

test('Lal Kitab natal chart and sign conversion', () => {
  assert.equal(vv.lal_kitab_house(11, 11), 1);
  assert.equal(vv.lal_kitab_house(11, 1), 3);
  const houses = vv.lal_kitab_chart(2451545, 28.6139, 77.209, vv.LAHIRI, 0);
  assert.equal(houses.length, 9);
  assert.ok(houses.every((house) => Number.isInteger(house) && house >= 1 && house <= 12));
  assert.equal(Math.abs(houses[7] - houses[8]), 6);
  assert.throws(() => vv.lal_kitab_house(0, 1), vv.VedhError);
});

test('Lal Kitab graha cycle and intermediary periods', () => {
  assert.deepEqual(Array.from(vv.lal_kitab_cycle(vv.JUPITER, 0)), [vv.JUPITER, vv.KETU, 0, 72, 0, 24]);
  assert.deepEqual(Array.from(vv.lal_kitab_cycle(vv.SATURN, 72)), [vv.RAHU, vv.MARS, 0, 72, 0, 24]);
  assert.throws(() => vv.lal_kitab_cycle(vv.URANUS, 0), vv.VedhError);
});

test('Lal Kitab annual and monthly charts', () => {
  const birth = [2451545, 28.6139, 77.209, vv.LAHIRI, 0];
  const natal = vv.lal_kitab_chart(...birth);
  const annual = vv.lal_kitab_varshphal(...birth, 1);
  assert.deepEqual(Array.from(annual), Array.from(natal, (h) => vv.lal_kitab_varshphal_house(1, h)));
  assert.equal(vv.lal_kitab_varshphal_month(4, 0, 8), 8);
  assert.equal(vv.lal_kitab_rotate_house(1, 12, 5), 6);
  assert.throws(() => vv.lal_kitab_varshphal_house(121, 1), vv.VedhError);
});

test('events, nulls and errors', () => {
  const jd = 2451545;
  const eclipse = vv.nextEvent(vv.LUNAR_ECLIPSE, vv.MOON, jd, jd + 400);
  assert.ok(eclipse.peak > jd);
  assert.equal(vv.next_station(vv.MERCURY, jd, jd + 1), null);
  assert.throws(() => vv.position(1e6, vv.MARS), vv.VedhError);
  assert.ok(Math.abs(vv.named_star_position(jd, 'Spica').longitude - 203.84) < 0.05);
});

test('general calculation, time and eclipses', () => {
  const jd = 2451545;
  const moon = vv.calc(jd, vv.MOON, vv.FLG_SPEED, vv.TROPICAL);
  assert.ok(moon[3] > 11 && moon[3] < 16);
  const utc = vv.utc_to_jd(2016, 12, 31, 23, 59, 60.5, vv.GREGORIAN_CALENDAR);
  assert.ok(Math.abs(utc[0] - 2457754.500795) < 1e-6);
  assert.ok(vv.calc(jd, vv.CUPIDO, 0, vv.TROPICAL)[0] >= 0);
  const lunar = vv.eclipse_attributes(vv.LUNAR_ECLIPSE, 2458327.35, NaN, NaN);
  assert.equal(lunar[5], 129);
  vv.set_user_orbit(0, jd, 2.77, 0.08, 10.6, 73, 80, 0, 0);
  assert.ok(vv.calc(jd, vv.USER_ORBIT, 1, vv.TROPICAL)[2] > 2);
});

test('cross-platform values, zero-padded batches and pack replacement', async () => {
  const jd = 2451545;
  const day = vv.julday(2024, 4, 8, 0, vv.GREGORIAN_CALENDAR);
  const span = vv.panchang_span(2460744.58, vv.LIMB_TITHI, vv.LAHIRI);
  const after = vv.panchang_span(span[2], vv.LIMB_TITHI, vv.LAHIRI);
  const series = vv.longitude_series(vv.MOON, vv.LAHIRI, jd, .25, 4);
  const days = vv.hindu_days(jd, 28.6139, 77.209, vv.LAHIRI, 2);
  assert.equal(span[2], after[1]);
  assert.equal(series.length, 400);
  assert.ok(series.slice(4).every((v) => v === 0));
  assert.equal(days.length, 372);
  assert.ok(days.slice(24).every((v) => v === 0));
  const results = {
    mars_state: vv.calc(jd, vv.MARS, vv.FLG_TRUEPOS | vv.FLG_ICRF | vv.FLG_XYZ | vv.FLG_SPEED, vv.TROPICAL),
    tithi_boundary: [span[0], span[2], after[0], after[1]],
    local_eclipse: vv.next_event_at_site(vv.SOLAR_ECLIPSE, vv.MOON, day, day + 1, 32.78306, -96.80667, 131, 0),
    positions_batch: vv.positions(jd, vv.LAHIRI, 1),
    longitude_series: series.slice(0, 4),
    hindu_days: days.slice(0, 24),
    // An OMM (JSON) through the text satellite API.
    satellite_omm: vv.sat_observe('{"EPOCH":"2008-09-20T12:25:40.104192","MEAN_MOTION":15.72125391,"ECCENTRICITY":0.0006703,"INCLINATION":51.6416,"RA_OF_ASC_NODE":247.4627,"ARG_OF_PERICENTER":130.536,"MEAN_ANOMALY":325.0288,"BSTAR":-1.1606e-05}', 2454730.1, 28.6139, 77.209, 216, 1010, 10, 1).out,
  };
  const fixture = await readFile(new URL('../../tests/binding_parity.tsv', import.meta.url), 'ascii');
  for (const row of fixture.trimEnd().split(/\r?\n/)) {
    if (row.startsWith('#')) continue;
    const [key, tol, ...values] = row.split('\t');
    assert.equal(results[key].length, values.length, key);
    for (const [i, value] of values.entries()) {
      assert.ok(Math.abs(results[key][i] - Number(value)) <= Number(tol), key + '[' + i + ']');
    }
  }
  const before = vv.data_range();
  const invalid = new Uint8Array(16);
  invalid.set(new TextEncoder().encode('VVDATA01'));
  await assert.rejects(vv.loadData(invalid), vv.VedhError);
  assert.deepEqual(vv.data_range(), before);
  vv.unload_data();
  assert.equal(vv.data_range(), null);
  await vv.loadData();
  assert.deepEqual(vv.positions(jd, vv.LAHIRI, 1), results.positions_batch);
  assert.equal(vv.data_pack_count(), 1);
  assert.equal(vv.data_pack_info(0)[4], 1);
  assert.equal(vv.data_verify(0), vv.OK);
});
