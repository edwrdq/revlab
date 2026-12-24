// Ten minutes of live engine with the window open and the picture moving: no underruns, counted in the audio callback.
// The engine idles, revs, holds and hits the limiter the whole time. The sound plays at 1% volume.
import { App, checkMax, checkMin, checkTrue, finish, note, sleep } from './driver.mjs';

const app = await App.start();
const engine = () => app.run('const s = await revlab.state(); return { ...s.engine, audio: s.audio };');
try {
  await sleep(500);
  await app.js(`const v = document.getElementById('volume'); v.value = 1; v.dispatchEvent(new Event('input'));`);
  await app.click('#run');
  await sleep(1000);
  await app.js('revlab.view.reset()');
  const steps = [['throttle 0', 6], ['throttle 1', 4], ['throttle 0', 5], ['throttle 0.3', 5], ['pull', 14], ['throttle 0.05', 6]];
  let top = 0, busy = 0, gaps = 0, e = await engine();
  for (let i = 0; e.audio.played_s < 600 && e.audio.running; i++) {
    const [line, s] = steps[i % steps.length];
    await app.run('await revlab.command(args[0])', line);
    for (let t = 0; t < s; t++) { await sleep(1000); e = await engine(); top = Math.max(top, e.rpm); busy = Math.max(busy, e.load);
      if (e.audio.underruns > gaps) { note(`${e.audio.underruns - gaps} underruns before ${e.audio.played_s.toFixed(0)} s, after "${line}", ${e.rpm.toFixed(0)} rpm, load ${(100 * e.load).toFixed(0)}%`); gaps = e.audio.underruns; } }
  }
  const v = await app.js('return { ...revlab.view.stats, now: performance.now() }');
  const fps = v.frames / ((v.now - v.since_ms) / 1000);
  note(`${e.name}: ${e.audio.played_s.toFixed(0)} s played on ${e.audio.device}, up to ${top.toFixed(0)} rpm, busiest second ${(100 * busy).toFixed(0)}% of a core, ${fps.toFixed(1)} fps${e.note ? ', "' + e.note + '"' : ''}`);
  checkMin('live engine played', e.audio.played_s, 600, ' s');
  checkMax('underruns in 10 minutes, counted in the callback', e.audio.underruns, 0);
  checkMin('viewport frame rate over the 10 minutes', fps, 30, ' fps');
} catch (e) { checkTrue(`no error (${e.message})`, false); }
await app.stop();
finish();
