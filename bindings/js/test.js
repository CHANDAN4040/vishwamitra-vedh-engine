import test from 'node:test';
import assert from 'node:assert/strict';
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
