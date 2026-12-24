// Stage 7 in the real window: start an engine, rev it with the throttle key, change presets, read the dials.
// The sound plays at 1% volume.
import { App, checkMax, checkMin, checkTrue, finish, note, sleep } from './driver.mjs';

const app = await App.start();
const engine = () => app.run('const s = await revlab.state(); return { ...s.engine, audio: s.audio };');
const quiet = () => app.js(`const v = document.getElementById('volume'); v.value = 1; v.dispatchEvent(new Event('input'));`);
const pick = (id) => app.js(`const p = document.getElementById('preset'); p.value = args0(arguments); p.dispatchEvent(new Event('change')); function args0(a) { return a[0]; }`, id);
try {
  await sleep(500);
  const ids = await app.js(`return [...document.getElementById('preset').options].map((o) => o.value)`);
  checkMin('engines in the preset picker', ids.length, 7);
  await quiet();
  await app.click('#run');
  await sleep(6000);
  let e = await engine();
  if (e.audio.null_device) note('no sound device opened, using the null device');
  note(`${e.name}: idle ${e.rpm.toFixed(0)} rpm, sound thread ${(100 * e.load).toFixed(0)}% of a core, device ${e.audio.device}, period ${e.audio.period_frames} frames`);
  checkMax('device buffer, as the latency test in tests/core/stage7.cpp assumes', e.audio.period_frames, 480, ' frames');
  checkTrue('the engine idles after Start', e.audio.running && e.rpm > 400 && e.rpm < 2000);
  const idle = e.rpm;
  await app.key(' ', true); await sleep(1500);
  e = await engine();
  const shown = Number(await app.text('#rpm'));
  checkMin('rpm after 1.5 s with Space held, from idle', e.rpm, idle + 2000, ' rpm');
  checkMin('rpm shown in the window at that moment', shown, idle + 1500, ' rpm');
  await app.key(' ', false); await sleep(5000);
  e = await engine();
  checkMax('rpm 5 s after letting go', e.rpm, 2500, ' rpm');
  await app.click('#pull'); await sleep(5000);
  e = await engine();
  checkMin('rpm 5 s into a full pull', e.rpm, 3000, ' rpm');
  await sleep(500);
  for (const id of ids) {
    await pick(id); await sleep(1500);
    await app.run('await revlab.command("throttle 0.6")');
    await sleep(2500);
    e = await engine();
    note(`${e.name}: ${e.rpm.toFixed(0)} rpm, sound thread ${(100 * e.load).toFixed(0)}% of a core, grid ${e.coarseness}, ${e.audio.underruns} underruns${e.note ? ', "' + e.note + '"' : ''}`);
    checkTrue(`${id} runs in the window`, e.id === id && e.audio.running && e.rpm > 1500);
    checkMax(`${id}: underruns in 4 s`, e.audio.underruns, 0);
  }
  if (process.env.REVLAB_SHOT) await app.screenshot(process.env.REVLAB_SHOT);
  await app.js('revlab.view.reset()'); await sleep(5000);
  const v = await app.js('return { ...revlab.view.stats, now: performance.now() }');
  checkMin('viewport frame rate with an engine running', v.frames / ((v.now - v.since_ms) / 1000), 30, ' fps');
  await app.click('#run'); await sleep(300);
  checkTrue('Stop stops the sound', !(await app.run('return (await revlab.state()).audio.running')));
} catch (e) { checkTrue(`no error (${e.message})`, false); }
await app.stop();
finish();
