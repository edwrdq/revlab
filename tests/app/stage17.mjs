// Stage 17 in the real window: gauges cold, warm and overheating, throttle, load and cooling by hand.
// The sound plays at 1% volume. Screenshots go to build/shots.
import { mkdirSync } from 'node:fs';
import { App, checkMax, checkMin, checkTrue, finish, note, root, sleep } from './driver.mjs';

const shots = root + 'build/shots'; mkdirSync(shots, { recursive: true });
const app = await App.start();
const st = () => app.run('return await revlab.state()');
const enter = async (line) => { await app.type('#command', line + '\uE007'); await sleep(150); };
const until = async (f, s = 60) => { const t = Date.now(); while (Date.now() - t < 1000 * s) { if (await f()) return true; await sleep(100); } return false; };
const size = (w, h) => app.run('const w = window.__TAURI__.window; await w.getCurrentWindow().setSize(new w.LogicalSize(args[0], args[1])); await new Promise((r) => setTimeout(r, 400));', w, h);
const shown = (id) => app.js(`const e = document.getElementById('g-' + arguments[0]); return { v: parseFloat(e.querySelector('b').textContent), state: e.className.replace('gauge in', '').trim(), words: e.title, back: getComputedStyle(e).backgroundColor }`, id);
const slide = async (id, v) => { await app.js(`const e = document.getElementById(arguments[0]); e.value = arguments[1]; e.dispatchEvent(new Event('input', { bubbles: true }))`, id, String(v)); await sleep(150); };
const why = () => app.js(`return document.getElementById('why').textContent.trim()`);
const row = async () => (await st()).engine.gauges.map((g) => `${g.name} ${g.v}${g.unit}${g.state ? ' (' + g.state + ')' : ''}`).join(', ');
const fails = []; const want = (what, ok) => { if (!ok) fails.push(what); };

try {
  await sleep(1500); await size(1440, 900); await enter('VOLUME,1'); await enter('EXAMPLE,k20a2');
  await until(async () => (await st()).engine?.fresh);
  // ---- cold, by the buttons ----
  await app.click('#cooling'); await app.click('#start-cold'); await sleep(300); await until(async () => (await st()).engine?.fresh);
  await app.click('#cooling'); want('cooling panel closes', await app.js(`return document.getElementById('cooling-tools').hidden`));
  await app.click('#sound'); await slide('brake', 40); await slide('pedal', 40); await sleep(2500);
  const names = await app.js(`return [...document.querySelectorAll('.gauge')].map((e) => e.id.slice(2)).join(' ')`);
  want('eight gauges: ' + names, names === 'coolant oil exhaust piston knock afr torque load');
  let c = await shown('coolant'), o = await shown('oil'); const coldWhy = await why();
  note('cold: ' + await row()); note(`"${coldWhy}"`); await app.screenshot(shots + '/17-cold.png');
  want('cold gauges are blue', c.state === 'cold' && o.state === 'cold' && c.back === 'rgb(196, 212, 244)'); want('cold oil is the reason', coldWhy.startsWith('Cold oil'));
  const coldTorque = (await st()).engine.rpm;
  // ---- warm ----
  await enter('WARMUP,50'); await until(async () => (await shown('oil')).v > 85, 40); await enter('WARMUP,1'); await sleep(1500);
  c = await shown('coolant'); o = await shown('oil'); note('warm: ' + await row()); note(`"${await why()}"`); await app.screenshot(shots + '/17-warm.png');
  want('warm gauges are plain', c.state === '' && o.state === '' && c.back === 'rgb(255, 255, 255)'); want('no reason when warm: ' + await why(), await why() === ''); want('warm, it turns faster against the same load', (await st()).engine.rpm > coldTorque + 50);
  // ---- load and throttle by hand ----
  const rpm = async () => (await st()).engine.rpm, r0 = await rpm(); await slide('brake', 100); await sleep(2500); const r1 = await rpm(); await slide('pedal', 60); await sleep(2500); const r2 = await rpm();
  note(`40% throttle: ${r0.toFixed(0)} rpm at 40% load, ${r1.toFixed(0)} at 100%. With 60% throttle ${r2.toFixed(0)}`);
  want('more load, less speed', r1 < r0 - 500); want('more throttle holds more speed', r2 > r1 + 150);
  const at = await app.js(`const b = document.getElementById('rev').getBoundingClientRect(); return [b.left + b.width / 2, b.top + b.height / 2].map(Math.round)`);
  const mouse = (a) => app.call('POST', app.session + '/actions', { actions: [{ type: 'pointer', id: 'mouse', parameters: { pointerType: 'mouse' }, actions: a }] });
  await slide('pedal', 25); await mouse([{ type: 'pointerMove', duration: 0, x: at[0], y: at[1] }, { type: 'pointerDown', button: 0 }]); await sleep(600); want('hold to rev opens the throttle', (await st()).session.throttle === 1);
  await mouse([{ type: 'pointerUp', button: 0 }]); await sleep(400); want('let go, the slider rules again', Math.abs((await st()).session.throttle - 0.25) < 1e-9 && await app.js(`return document.getElementById('pedal').value`) === '25');
  // ---- cooling panel ----
  await app.click('#cooling');
  for (const [id, v, key, f] of [['air', 30, 'air_C', 1], ['radiator', 80, 'radiator', 100], ['thermostat', 85, 'thermostat_C', 1], ['warmup', 5, 'warmup', 1]]) { await app.type('#s-' + id, v + '\uE007'); await sleep(300); want(id, Math.abs((await st()).session[key] * f - v) < 1e-6); }
  for (const f of ['OFF', 'ON', 'AUTO']) { await app.click(`[data-fan=${f}]`); await sleep(200); want('fan ' + f, (await st()).session.fan === f && await app.js(`return document.querySelector('[data-fan=${f}]').getAttribute('aria-pressed') === 'true'`)); }
  for (const [w, h] of [[1440, 900], [1100, 700], [1000, 800]]) {
    await size(w, h); await app.screenshot(`${shots}/17-cooling-${w}.png`);
    const bad = await app.js(`const p = document.getElementById('cooling-tools').getBoundingClientRect(), g = document.getElementById('gauges').getBoundingClientRect(), out = [];
      if (p.bottom > g.top + 1 || p.top < 0 || p.right > innerWidth) out.push('panel'); for (const e of document.querySelectorAll('.gauge, .gauge span, .gauge b, .tools label, #why')) if (e.scrollWidth > e.clientWidth + 1 && e.clientWidth) out.push(e.textContent); return out`);
    want(`all of it visible at ${w}: ${bad}`, !bad.length);
  }
  await size(1440, 900); await app.click('#start-warm'); await sleep(300); await until(async () => (await st()).engine?.fresh); await app.click('#cooling');
  // ---- too small a radiator at full load ----
  await enter('AIR,25'); await enter('THERMOSTAT,78'); await enter('RADIATOR,30'); await enter('WARMUP,10'); await slide('brake', 50); await slide('pedal', 100); await sleep(1200);
  const t0 = parseFloat((await shown('torque')).v), n0 = (await st()).audio.underruns;
  want('coolant turns amber', await until(async () => (await shown('coolant')).state === 'warn', 20));
  want('then red', await until(async () => (await shown('coolant')).state === 'hot', 30)); want('and says so', /danger/.test((await shown('coolant')).words));
  want('the reason speaks of overheating or worn rings', await until(async () => /Overheating|Worn rings/.test(await why()), 40)); await enter('WARMUP,1'); await sleep(500);
  note('overheating: ' + await row()); note(`"${await why()}"`); await app.screenshot(shots + '/17-hot.png');
  await enter('WARMUP,20'); want('damage is in the log', await until(async () => (await app.run('return await revlab.command("log")')).lines.some((l) => l.bad && l.t.includes('Overheating has scuffed')), 40));
  await until(async () => (await shown('torque')).v < 0.93 * t0, 40); await enter('WARMUP,1'); await sleep(1000); const t1 = (await shown('torque')).v; note(`torque at the same throttle and load: ${t0} before, ${t1} lb-ft after`); want('the damage costs power', t1 < 0.95 * t0);
  await enter('RADIATOR,100'); await enter('REPAIR'); await sleep(500); await until(async () => (await st()).engine?.fresh); await sleep(2000); const t2 = (await shown('torque')).v; want(`REPAIR brings it back: ${t2}`, t2 > 0.97 * t0);
  want('no gauge red after it', (await st()).engine.gauges.every((g) => g.state !== 'hot'));
  const gaps = (await st()).audio.underruns - n0;
  // ---- a rotary has a rotor ----
  await slide('pedal', 0); await enter('EXAMPLE,renesis_hp'); await until(async () => (await st()).engine?.fresh); await sleep(500); want('rotor instead of piston', (await app.text('#g-piston')).startsWith('Rotor'));
  checkMax('things that did not do what they should', fails.length, 0); for (const f of fails) note('failed: ' + f);
  checkMax('underruns through overheating and repair', gaps, 0);
  checkMin('smallest gauge text', await app.js(`return Math.min(...[...document.querySelectorAll('.gauge span, .gauge b, .gauge i')].map((e) => parseFloat(getComputedStyle(e).fontSize)))`), 13, ' px');
} catch (e) { for (const f of fails) note('failed: ' + f); checkTrue(`no error (${e.message})`, false); }
await app.stop();
finish();
