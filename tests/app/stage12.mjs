// Stage 12 in the real window: every control of the rendered view, mouse and keys, the picture's speed with the sound on, and
// screenshots of every preset for looking at. Sound at 1% volume. Screenshots go to build/shots.
import { existsSync, mkdirSync, readFileSync, rmSync } from 'node:fs';
import { App, checkMax, checkMin, checkTrue, finish, note, root, sleep } from './driver.mjs';

const file = root + 'build/stage12-window.png', shots = root + 'build/shots';
rmSync(file, { force: true }); mkdirSync(shots, { recursive: true });
process.env.REVLAB_DIALOG = file;
const app = await App.start();
const st = () => app.run('return await revlab.state()');
const solid = async () => (await st()).view.solid;
const enter = async (line) => { await app.type('#command', line + '\uE007'); await sleep(120); };
const click = async (css) => { await app.click(css); await sleep(120); };
const until = async (f, s = 20) => { const t = Date.now(); while (Date.now() - t < 1000 * s) { if (await f()) return true; await sleep(50); } return false; };
const mouse = (...a) => app.call('POST', app.session + '/actions', { actions: [{ type: 'pointer', id: 'mouse', parameters: { pointerType: 'mouse' }, actions: a }] });
const middle = () => app.js(`const b = document.querySelector('#screen').getBoundingClientRect(); return [Math.round(b.left + b.width / 2), Math.round(b.top + b.height / 2)];`);
const pressed = (css) => app.js(`return document.querySelector(arguments[0]).getAttribute('aria-pressed') === 'true'`, css);
const fails = []; let n = 0;
const want = (what, ok) => { n++; if (!ok) fails.push(what); };
const verdict = (name) => { checkMax(`${name}: ${n} tried, not doing what they should`, fails.length, 0); for (const f of fails) note('failed: ' + f); fails.length = 0; n = 0; };

try {
  await sleep(1200); await enter('VOLUME,1');
  await app.run('const w = window.__TAURI__.window; await w.getCurrentWindow().setSize(new w.LogicalSize(1440, 900)); await new Promise((r) => setTimeout(r, 400));');
  want('tools hidden before', await app.js(`return document.getElementById('solid-tools').hidden`));
  await click('[data-plot=SOLID]'); want('solid model shown', await until(async () => (await solid())?.fresh)); await sleep(200);
  want('tools shown', !(await app.js(`return document.getElementById('solid-tools').hidden`))); want('mesh and stepper hidden', await app.js(`return document.getElementById('mesh').hidden && document.getElementById('step').hidden`));
  want('Shaded pressed', await pressed('#shaded'));
  // ---- the row of tools ----
  await click('#inside'); want('See inside', (await solid()).inside && await pressed('#inside') && !(await pressed('#shaded'))); await app.screenshot(shots + '/12-inside.png');
  await app.js(`const e = document.getElementById('explode'); e.value = 60; e.dispatchEvent(new Event('input', { bubbles: true }));`); await sleep(200); want('Explode', (await solid()).explode === 60);
  await click('#shaded'); let s = await solid(); want('Shaded', !s.inside && s.explode === 0 && await pressed('#shaded'));
  await click('#edges'); want('Edges off', !(await solid()).edges); await click('#edges'); want('Edges on', (await solid()).edges);
  for (const f of ['POLISHED', 'PAINTED', 'CAST']) { await click(`[data-finish=${f}]`); want('Finish ' + f, (await solid()).finish === f && await pressed(`[data-finish=${f}]`)); }
  await app.js(`const e = document.getElementById('paint'); e.value = '#1040a0'; e.dispatchEvent(new Event('input', { bubbles: true }));`); await sleep(200); want('paint', (await solid()).paint === '#1040a0'); await enter('PAINT,#A01818'); want('PAINT typed', (await solid()).paint === '#a01818');
  let z = (await solid()).zoom; await click('#zoom-in'); want('zoom in', (await solid()).zoom > z); await click('#zoom-out'); want('zoom out', Math.abs((await solid()).zoom - z) < 1e-6);
  // ---- mouse and keys ----
  const [x, y] = await middle(); let a = await solid();
  await mouse({ type: 'pointerMove', x, y }, { type: 'pointerDown', button: 0 }, { type: 'pointerMove', x: x + 60, y: y + 25, duration: 200 }, { type: 'pointerMove', x: x + 100, y: y + 40, duration: 200 }, { type: 'pointerUp', button: 0 }); await sleep(300);
  let b = await solid(); want('drag turns it', Math.abs(b.yaw - (a.yaw - 40)) < 1.5 && Math.abs(b.pitch - (a.pitch + 16)) < 1.5); want('a drag picks nothing', b.select === -1);
  await app.js(`document.getElementById('screen').dispatchEvent(new WheelEvent('wheel', { deltaY: -200, bubbles: true, cancelable: true }))`); await sleep(200); want('wheel', (await solid()).zoom > 1.2);
  await click('#reset-view'); b = await solid(); want('Reset', b.yaw === 32 && b.pitch === 22 && b.zoom === 1);
  await app.js(`document.getElementById('screen').focus()`);
  for (const [k, f] of [['\uE012', (p, q) => q.yaw > p.yaw], ['\uE014', (p, q) => q.yaw < p.yaw], ['\uE013', (p, q) => q.pitch > p.pitch], ['\uE015', (p, q) => q.pitch < p.pitch], ['+', (p, q) => q.zoom > p.zoom], ['-', (p, q) => q.zoom < p.zoom]]) { const p = await solid(); await app.key(k, true); await app.key(k, false); await sleep(200); want('key ' + k.charCodeAt(0).toString(16), f(p, await solid())); }
  for (let i = 0; i < 30; i++) { await app.key('\uE013', true); await app.key('\uE013', false); } await sleep(300); want('stops before it flips', (await solid()).pitch === 80); await click('#reset-view');
  // ---- tree and picture ----
  await click('#part-headers'); want('tree outlines the part', (await solid()).select === 3); await sleep(200); await app.screenshot(shots + '/12-headers.png');
  await mouse({ type: 'pointerMove', x, y }, { type: 'pointerDown', button: 0 }, { type: 'pointerUp', button: 0 }); await sleep(300);
  s = await solid(); const names = await app.js(`return [...document.querySelectorAll('#tree button')].map((e) => e.getAttribute('aria-pressed'))`); want('a click selects in the tree', s.select >= 0 && names[s.select] === 'true');
  await mouse({ type: 'pointerMove', x: x - 330, y: y - 200 }, { type: 'pointerDown', button: 0 }, { type: 'pointerUp', button: 0 }); await sleep(300); want('a click beside it lets go', (await solid()).select === -1);
  // ---- render ----
  want('no picture to save yet', await app.js(`return document.getElementById('save-picture').disabled`));
  await click('#render'); want('starts', await until(async () => (await solid()).share > 0.2)); await app.screenshot(shots + '/12-rendering.png'); await click('#edges'); want('a change cancels it', (await solid()).render === ''); await click('#edges');
  await click('#render'); want('finishes', await until(async () => (await solid()).render === 'done', 60)); await sleep(300); await app.screenshot(shots + '/12-render.png');
  await click('#save-picture'); want('Save picture', await until(async () => existsSync(file), 5)); if (existsSync(file)) want('is a PNG', readFileSync(file).subarray(1, 4).toString() === 'PNG');
  await mouse({ type: 'pointerMove', x, y }, { type: 'pointerDown', button: 0 }, { type: 'pointerMove', x: x + 30, y, duration: 100 }, { type: 'pointerUp', button: 0 }); await sleep(300); want('a drag cancels it', (await solid()).render === '');
  await enter('PLOT,TEMP'); want('commands bring it up', (await st()).view.solid === undefined); for (const [c, f] of [['EXPLODE,30', (q) => q.explode === 30], ['INSIDE,ON', (q) => q.inside], ['SHADED', (q) => !q.inside && q.explode === 0], ['ZOOM,200', (q) => q.zoom === 2], ['RESETVIEW', (q) => q.zoom === 1], ['FINISH,POLISHED', (q) => q.finish === 'POLISHED'], ['FINISH,CAST', (q) => q.finish === 'CAST'], ['EDGES,OFF', (q) => !q.edges], ['EDGES,ON', (q) => q.edges]]) { await enter(c); want(c, f(await solid())); }
  verdict('Controls of the rendered view');

  // ---- speed with the sound on ----
  await enter('EXAMPLE,v12'); await enter('SOUND,ON'); await until(async () => { const q = await st(); return q.engine?.fresh && q.audio.running && q.view.solid.fresh; }); await sleep(1500);
  const u0 = (await st()).audio.underruns; await app.run('await revlab.command("throttle 0.5"); revlab.view.reset();'); await sleep(3000); await enter('RENDER'); await sleep(3000); await enter('INSIDE,ON'); await sleep(3000); await app.run('await revlab.command("throttle 0")');
  const v = await app.js('return { ...revlab.view.stats, now: performance.now() }'), q = await st();
  checkMin('frame rate of the V12 with sound, one render in between', v.frames / ((v.now - v.since_ms) / 1000), 30, ' fps'); checkMax('underruns meanwhile', q.audio.underruns - u0, 0); await enter('SOUND,OFF'); await enter('SHADED');

  // ---- every preset, for looking at ----
  let bad = 0; for (const e of (await app.run('return await revlab.command("engines")')).engines) {
    await enter('EXAMPLE,' + e.id); if (!(await until(async () => { const r = await st(); return r.view.solid?.fresh && !r.session.solving; }))) { bad++; note(e.id + ' has no block'); } await sleep(250); await app.screenshot(`${shots}/12-${e.id}.png`);
  }
  checkMax('presets without a rendered block in the window', bad, 0);
} catch (e) { checkTrue(`no error (${e.message})`, false); }
await app.stop(); rmSync(file, { force: true });
finish();
