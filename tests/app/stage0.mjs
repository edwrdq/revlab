// Stage 0 in the real window: one number through every layer, frame rate, sound without underruns.
import { execFileSync } from 'node:child_process';
import { readFileSync } from 'node:fs';
import { App, appPath, checkMax, checkMin, checkTrue, finish, note, root, sleep } from './driver.mjs';

const app = await App.start();
try {
  const ref = parseFloat(execFileSync(root + 'build/revlab-tool', ['calc', '0.7']));
  const rust = parseFloat(execFileSync(appPath, ['--calc', '0.7']));
  checkMax('same number in C++ and Rust, relative error', Math.abs(rust / ref - 1), 1e-12);
  await app.click('#menu-help'); await app.click('#help-test');
  await app.type('#calc-x', '0.7');
  await app.click('#calc');
  await sleep(300);
  checkMax('same number in the page after a real click, relative error', Math.abs(parseFloat(await app.text('#calc-out')) / ref - 1), 1e-12);

  await app.click('#self-test .shut');

  let a = await app.run(`
    await revlab.command('view test'); await revlab.command('volume 0.01'); await revlab.command('sound sine');
    return (await revlab.state()).audio;`);
  if (a.null_device || !a.running) {
    note('no sound device opened, using the null device');
    await app.run(`await revlab.command('sound sine null');`);
  }
  // 60 s of sound; the frame rate is taken over the first 20 s, then the window is resized over and over
  await app.js('revlab.view.reset()');
  await sleep(20000);
  const v = await app.js('return { ...revlab.view.stats, now: performance.now() }');
  const fps = v.frames / ((v.now - v.since_ms) / 1000);
  const sizes = [];
  for (let i = 0; i < 38; i++) {
    await app.run(`const w = window.__TAURI__.window; await w.getCurrentWindow().setSize(new w.LogicalSize(args[0], args[1]));`, 900 + (i % 5) * 60, 640 + (i % 4) * 30);
    await sleep(1000);
    sizes.push(await app.js('return innerWidth + "x" + innerHeight'));
  }
  for (;;) { a = await app.run(`return (await revlab.state()).audio;`); if (a.played_s >= 60 || !a.running) break; await sleep(200); }
  await app.run(`await revlab.command('sound off');`);
  const gpu = (() => { try { return readFileSync('/proc/driver/nvidia/version', 'utf8') && 'yes (NVIDIA present)'; } catch { return 'no NVIDIA driver'; } })();
  note(`${v.w} x ${v.h}, 3528 quads: ${fps.toFixed(1)} fps, ${(v.transfer_ms / v.frames).toFixed(2)} ms request and transfer, ${(v.draw_ms / v.frames).toFixed(2)} ms expand and draw. GPU: ${gpu}`);
  note(`sound: ${a.device} (${a.backend}), ${a.callbacks} callbacks, ${a.played_s.toFixed(1)} s played, period ${a.period_frames} frames`);
  checkMin('viewport frame rate over 20 s, request to drawn', fps, 30, ' fps');
  checkMin('different window sizes reached while playing', new Set(sizes).size, 3);
  checkMin('sine played', a.played_s, 60, ' s');
  checkMax('underruns in 60 s, counted in the callback', a.underruns, 0);
  checkTrue('sound went to a real device or the null device is stated above', a.callbacks > 0);
} catch (e) { checkTrue(`no error (${e.message})`, false); }
await app.stop();
finish();
