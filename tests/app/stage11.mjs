// Stage 11 in the real window: every button, field, menu item and command, the layout against the design, Solve with sound.
// The sound plays at 1% volume. Screenshots go to build/shots.
import { existsSync, mkdirSync, readFileSync, rmSync } from 'node:fs';
import { App, checkMax, checkMin, checkTrue, finish, note, root, sleep } from './driver.mjs';

const file = root + 'build/stage11-window.revlab', shots = root + 'build/shots';
rmSync(file, { force: true }); mkdirSync(shots, { recursive: true });
process.env.REVLAB_DIALOG = file;  // what the system's file dialog would answer
const app = await App.start();
const st = () => app.run('return await revlab.state()');
const log = async () => (await app.run('return await revlab.command("log")')).lines;
const enter = async (line) => { await app.type('#command', line + '\uE007'); await sleep(120); };
const click = async (css) => { await app.click(css); await sleep(120); };
const until = async (f, s = 60) => { const t = Date.now(); while (Date.now() - t < 1000 * s) { if (await f()) return true; await sleep(100); } return false; };
const size = (w, h) => app.run('const w = window.__TAURI__.window; await w.getCurrentWindow().setSize(new w.LogicalSize(args[0], args[1])); await new Promise((r) => setTimeout(r, 400));', w, h);
const last = async (n = 1) => (await log()).slice(-n).map((l) => l.t);
const fails = [];
const want = (what, ok) => { if (!ok) fails.push(what); return ok; };
const verdict = (name, n) => { checkMax(`${name}: ${n} tried, not doing what they should`, fails.length, 0); for (const f of fails) note('failed: ' + f); fails.length = 0; };

try {
  await sleep(1500); await enter('VOLUME,1');
  // ---- layout beside the design, 1440 wide ----
  await size(1440, 900);
  await app.screenshot(shots + '/11-1440.png');
  const L = await app.js(`
    const r = (s) => { const b = document.querySelector(s).getBoundingClientRect(); return [b.left, b.top, b.width, b.height]; }, c = (s, p) => getComputedStyle(document.querySelector(s))[p];
    return { win: [innerWidth, innerHeight], model: r('#model'), middle: r('#middle'), right: r('#right'), session: r('#session'), title: r('header'), solve: r('#solve'),
      colours: { body: c('body', 'backgroundColor'), button: c('#solve', 'backgroundColor'), title: c('header', 'backgroundColor'), head: c('h2', 'backgroundColor'), light: c('#solve', 'borderTopColor'), dark: c('#solve', 'borderBottomColor'), pressed: c('#mesh', 'backgroundColor'), pick: c('#tree button[aria-pressed=true]', 'backgroundColor'), hp: c('#hp', 'color'), tq: c('#tq', 'color') },
      font: c('body', 'fontFamily'), px: c('body', 'fontSize'), log: c('#log', 'fontFamily'), bevel: c('#solve', 'borderTopWidth'), round: c('#solve', 'borderRadius'), shadow: c('#solve', 'boxShadow'), low: Math.min(...[...document.querySelectorAll('nav button, #modes button, #form button')].filter((b) => b.offsetParent).map((b) => b.getBoundingClientRect().height)) };`);
  const design = { body: 'rgb(174, 183, 191)', button: 'rgb(185, 194, 202)', title: 'rgb(18, 48, 124)', head: 'rgb(91, 111, 134)', light: 'rgb(238, 242, 245)', dark: 'rgb(85, 96, 106)', pressed: 'rgb(152, 163, 173)', pick: 'rgb(18, 48, 124)', hp: 'rgb(160, 0, 0)', tq: 'rgb(10, 42, 138)' };
  checkMax('colours that differ from the design', Object.keys(design).filter((k) => L.colours[k] !== design[k]).length, 0);
  // positions read from revlab-pack/screenshots, 1440 x 892: columns at 4, 284 and 1064, desk from 76
  const off = Math.max(Math.abs(L.model[0] - 4), Math.abs(L.model[2] - 276), Math.abs(L.middle[0] - 284), Math.abs(L.right[0] - 1064), Math.abs(L.right[2] - 372), Math.abs(L.model[1] - 76), Math.abs(L.solve[2] - 120));
  checkMax('columns and rows against the screenshots at 1440 wide', off, 2, ' px');
  checkTrue('fonts, bevels and square corners as in the design', L.font.startsWith('Arial') && L.px === '14px' && L.log.includes('Courier New') && L.bevel === '2px' && L.round === '0px' && L.shadow === 'none');
  checkMin('lowest button', L.low, 34, ' px');

  // ---- nothing cut off at 1100 x 700, one column below ----
  const cut = () => app.js(`
    const bad = [], W = innerWidth, H = innerHeight;
    for (const e of document.querySelectorAll('button, input, h2, svg text, #curves, #pressure, #screen, #log, #curves-note, #pressure-note')) {
      if (!e.checkVisibility || !e.checkVisibility()) continue; const b = e.getBoundingClientRect(); if (!b.width) continue;
      if (b.left < -0.5 || b.right > W + 0.5 || b.top < -0.5 || b.bottom > H + 0.5) bad.push((e.id || e.textContent.slice(0, 20)) + ' ' + [b.left, b.top, b.right, b.bottom].map(Math.round));
      if (e.matches('button, h2') && e.scrollWidth > e.clientWidth + 1) bad.push('text of ' + (e.id || e.textContent));
    }
    for (const s of ['#model', '#middle', '#right', '#session', 'nav', 'header']) { const e = document.querySelector(s); if (e.scrollHeight > e.clientHeight + 1 || e.scrollWidth > e.clientWidth + 1) bad.push(s + ' overflows'); }
    return bad;`);
  await size(1100, 700); await app.screenshot(shots + '/11-1100.png');
  const c1 = await cut(); for (const b of c1) note('cut off: ' + b);
  checkMax('things cut off at 1100 x 700', c1.length, 0);
  const small = await app.js('return innerWidth + "x" + innerHeight'); note(`window at its smallest three columns: ${small}`);
  await size(1000, 800); await app.screenshot(shots + '/11-1000.png');
  checkMax('columns below 1100', await app.js(`return new Set([...document.querySelectorAll('.desk > section')].map((e) => Math.round(e.getBoundingClientRect().left))).size`), 1);
  checkTrue('and no sideways scrolling', await app.js('return document.documentElement.scrollWidth <= innerWidth'));
  await size(1440, 900);

  // ---- every number: lower, raise, type, out of range ----
  let n = 0;
  const fieldsOf = () => app.js(`return [...document.querySelectorAll('#form .field input')].map((i) => i.id)`);
  const parts = () => app.js(`return [...document.querySelectorAll('#tree button')].map((b) => b.id)`);
  const command = (id) => id.slice(2).toUpperCase();
  const numbers = async () => {
    for (const part of await parts()) {
      await click('#' + part);
      if (await app.js(`return !!document.getElementById('more')`)) { if (await app.js(`return document.getElementById('more').getAttribute('aria-expanded')`) !== 'true') await click('#more'); want(part + ' more', await app.js(`return document.getElementById('more').getAttribute('aria-expanded') === 'true'`)); n++; }
      for (const id of await fieldsOf()) {
        const info = (await app.run('return await revlab.command("form")')).fields.find((f) => f.cmd === command(id)), v = info.value ?? info.start;
        const value = () => app.js(`return document.getElementById(arguments[0]).value`, id);
        if (v < info.hi) { await click(`#${id}-up`); want(`${id} +`, (await last(3)).some((t) => t.startsWith(`> ${info.cmd},`)) && await value() !== String(v)); n++; }
        await click(`#${id}-down`); n++;
        if (v > info.lo) want(`${id} -`, (await log()).some((l) => l.t.startsWith(`> ${info.cmd},`)));
        const to = +(info.lo + Math.round((info.hi - info.lo) / info.step / 2) * info.step).toFixed(3);
        await app.type('#' + id, to + '\uE007'); await sleep(250); want(`${id} typed ${to}, shows ${await value()}`, Math.abs(Number(await value()) - to) < 0.51 * info.step); n++;
        await app.type('#' + id, '999999\uE007'); await sleep(250); want(`${id} too much`, (await log()).slice(-3).some((l) => l.bad && l.t.includes('Used '))); n++;
        await app.type('#' + id, 'x\uE007'); await sleep(200); want(`${id} not a number`, (await log()).slice(-2).some((l) => l.bad && l.t.includes('needs a number'))); n++;
        await enter(`${info.cmd},${v}`);
      }
    }
  };
  for (const e of ['NEW', 'LAYOUT,V', 'LAYOUT,ROTARY']) { await enter(e); await numbers(); }
  verdict('buttons and fields of the forms', n); n = 0;
  await enter('NEW');
  for (const [css, title] of [['#c-layout-v', 'V4'], ['#c-layout-flat', 'Flat-4'], ['#c-layout-inline', 'Inline-4'], ['#c-layout-rotary', '2-rotor']]) { await click('#part-block'); await click(css); want(css, (await st()).session.title.includes(title)); n++; }
  await click('#part-ports');
  for (const p of ['peripheral', 'bridge', 'side']) { await click('#c-port-' + p); want('port ' + p, (await st()).session.code.includes('_' + p + '_')); n++; }
  await enter('NEW'); await enter('LAYOUT,V'); await enter('CYL,8'); await click('#part-block'); if (!(await app.js(`return !!document.getElementById('c-crank-flat')`))) await click('#more');
  await click('#c-crank-flat'); want('crank flat', (await st()).session.code.includes('crank:flat')); await click('#c-crank-cross'); want('crank cross', !(await st()).session.code.includes('crank')); n += 2;
  await click('#part-engine-computer'); if (!(await app.js(`return !!document.getElementById('t-ignmap-4000-1')`))) await click('#more');
  for (const [id, v, back] of [['t-ignmap-4000-1', '-3', 'ignmap'], ['t-fuelmap-6000-1', '12.1', 'fuelmap']]) { await app.type('#' + id, v + '\uE007'); await sleep(300); want(id, (await st()).session.code.includes(back)); await click('#off-' + back); want(back + ' off', !(await st()).session.code.includes(back)); n += 2; }
  await click('#part-cams'); if (!(await app.js(`return !!document.getElementById('t-phase-3000-0')`))) await click('#more');
  await app.type('#t-phase-3000-0', '20\uE007'); await sleep(300); want('phase table', (await st()).session.code.includes('phase')); n++;
  verdict('choices and tables', n); n = 0;

  // ---- viewport ----
  await enter('NEW'); await until(async () => (await st()).engine?.fresh);
  for (const p of ['PRES', 'VEL', 'STRESS', 'SOLID', 'TEMP']) { await click(`[data-plot=${p}]`); await sleep(150); const s = await st(); want('plot ' + p, s.view.plot === p && await app.js(`return document.querySelector('[data-plot=${p}]').getAttribute('aria-pressed') === 'true'`) && (await last())[0] === '> PLOT,' + p); n++; }
  await click('#mesh'); want('mesh off', !(await st()).view.mesh); await click('#mesh'); want('mesh on', (await st()).view.mesh); n += 2;
  for (const w of ['Cylinder 1', 'Cylinder 2']) { await click('#next'); want(w, (await app.text('#shown')) === w); n++; }
  await click('#prev'); await click('#prev'); want('all cylinders', (await app.text('#shown')) === 'All cylinders'); await click('#prev'); want('round to the last', (await app.text('#shown')) === 'Cylinder 4'); await click('#next'); n += 3;
  verdict('viewport controls', n); n = 0;

  // ---- menus ----
  const item = async (menu, id) => { await click('#menu-' + menu); await click('#' + id); await sleep(150); };
  await enter('BORE,93'); await item('file', 'file-save'); want('save', existsSync(file) && JSON.parse(readFileSync(file)).engine.bore_mm === 93 && !(await st()).session.dirty); n++;
  await enter('BORE,94'); await item('file', 'file-save-as'); want('save as', JSON.parse(readFileSync(file)).engine.bore_mm === 94); n++;
  await item('file', 'file-new'); want('new', (await st()).session.title.includes('86 × 86')); n++;
  await item('file', 'file-open'); want('open', (await st()).session.title.includes('94 × 86')); n++;
  await item('file', 'file-copy'); const code = (await st()).session.code;
  await app.click('#command');
  await app.call('POST', app.session + '/actions', { actions: [{ type: 'key', id: 'keys', actions: [{ type: 'keyDown', value: '\uE009' }, { type: 'keyDown', value: 'v' }, { type: 'keyUp', value: 'v' }, { type: 'keyUp', value: '\uE009' }] }] }); await sleep(200);
  want('copy share code, then paste', await app.js(`return document.getElementById('command').value`) === code); n++;
  await app.js(`document.getElementById('command').value = ''`);
  await item('file', 'file-clear'); want('clear', (await log()).length === 0); n++;
  await item('help', 'help-commands'); want('help', (await log()).some((l) => l.t.includes('BORE'))); n++;
  await item('help', 'help-test'); want('self test', await app.js(`return document.getElementById('self-test').open`)); await click('#self-test .shut'); n++;
  await item('help', 'help-about'); want('about', await app.js(`return document.getElementById('about').open`)); await click('#about .shut'); n++;
  for (const id of await app.js(`return [...document.querySelectorAll('#examples button')].map((b) => b.id)`)) { await item('examples', id); want(id, (await st()).session.code.endsWith('_p:' + id.slice(8).replace(/_/g, '-'))); n++; }
  await enter('CR,9.9'); await item('file', 'file-close'); want('close asks', await app.js(`return document.getElementById('ask-close').open`)); await click('#ask-cancel'); want('and can be cancelled', !(await app.js(`return document.getElementById('ask-close').open`))); n += 2;
  await click('#close'); want('close button asks', await app.js(`return document.getElementById('ask-close').open`)); await click('#ask-cancel'); n++;
  const before = await app.js('return innerWidth'); await click('#maximise'); await sleep(500); want('maximise', await app.js('return innerWidth') > before); await click('#maximise'); await sleep(500); n++;
  // the menus by keyboard
  await app.js(`document.getElementById('menu-file').focus()`);
  for (const k of ['\uE015', '\uE015']) { await app.key(k, true); await app.key(k, false); }
  want('menu by arrow keys', await app.js(`return document.activeElement.id`) === 'file-open'); await app.key('\uE00C', true); await app.key('\uE00C', false); want('menu closed by Escape', await app.js(`return document.getElementById('menu-file').getAttribute('aria-expanded')`) === 'false'); n += 2;
  verdict('menu items and window buttons', n); n = 0;

  // ---- every command, typed ----
  await enter('NEW');
  const typed = [['cyl 6', 'Inline-6'], ['Stroke,90', '86 × 90'], ['LAYOUT,V', 'V6'], ['layout flat', 'Flat-6'], ['LAYOUT,INLINE', 'Inline-6']];
  for (const [c, t] of typed) { await enter(c); want(c, (await st()).session.title.includes(t)); n++; }
  for (const [c, f] of [['PLOT,PRES', (s) => s.view.plot === 'PRES'], ['plot temp', (s) => s.view.plot === 'TEMP'], ['PLOT,VEL', (s) => s.view.plot === 'VEL'], ['PLOT,STRESS', (s) => s.view.plot === 'STRESS'], ['PLOT,SOLID', (s) => s.view.plot === 'SOLID'], ['SHOW,2', (s) => s.view.show === 2], ['SHOW,ALL', (s) => s.view.show === 0], ['MESH,OFF', (s) => !s.view.mesh], ['MESH,ON', (s) => s.view.mesh], ['VOLUME,1', (s) => Math.abs(s.audio.volume - 0.01) < 1e-9], ['PLOT,TEMP', (s) => s.view.plot === 'TEMP'], ['LOAD,V12_86x86_cr11_cam58_h620_i1_f12.8_b0_r8400', (s) => s.session.title.includes('V12, 86 × 86')], ['EXAMPLE,k20a2', (s) => s.session.title.includes('Inline-4')]]) { await enter(c); want(c, f(await st())); n++; }
  await enter('SHARE'); want('SHARE', (await last())[0].includes((await st()).session.code)); await enter('REPAIR'); want('REPAIR', (await last(2))[0] === '> REPAIR'); await enter('HELP'); want('HELP', (await log()).length > 6); n += 3;
  await enter('WHATEVER'); want('unknown', (await log()).at(-1).bad && (await last())[0].includes('HELP')); await enter('CLEAR'); want('CLEAR', (await log()).length === 0); n += 2;
  verdict('commands, typed', n); n = 0;

  // ---- revs, sound ----
  await until(async () => (await st()).engine?.fresh);
  await click('#sound'); want('sound on', (await st()).session.sound); await sleep(4000);
  let s = await st(); const idle = s.engine.rpm; want('idles', s.audio.running && idle > 400 && idle < 2000);
  const rect = await app.js(`const b = document.getElementById('rev').getBoundingClientRect(); return [b.left + b.width / 2, b.top + b.height / 2].map(Math.round)`);
  const mouse = (a) => app.call('POST', app.session + '/actions', { actions: [{ type: 'pointer', id: 'mouse', parameters: { pointerType: 'mouse' }, actions: a }] });
  await mouse([{ type: 'pointerMove', duration: 0, x: rect[0], y: rect[1] }, { type: 'pointerDown', button: 0 }]); await sleep(1200);
  want('hold to rev with the mouse', (await st()).engine.rpm > idle + 1500); await mouse([{ type: 'pointerUp', button: 0 }]); await sleep(4000); want('and let go', (await st()).engine.rpm < 2500);
  await app.js(`document.getElementById('screen').focus()`); await app.key(' ', true); await sleep(1200); want('space bar', (await st()).engine.rpm > idle + 1500); await app.key(' ', false); await sleep(3000); n += 5;
  await enter('PULL'); await sleep(2500); want('PULL', (await st()).engine.rpm > 2300); await enter('HOLD,4000'); await sleep(1500); want('HOLD', Math.abs((await st()).engine.rpm - 4000) < 50); await enter('HOLD,0'); await enter('THROTTLE,0'); n += 2;
  verdict('rev and sound controls', n); n = 0;

  // ---- Solve with the sound on ----
  await sleep(2500); await app.js('revlab.view.reset()');
  const u0 = (await st()).audio.underruns; let t0 = Date.now(), slow = 0, said = new Set(), pts = new Set();
  await click('#solve');
  for (;;) { const t = Date.now(); s = await st(); slow = Math.max(slow, Date.now() - t); said.add(s.session.status.replace(/[\d.]+/g, '#')); pts.add(await app.js(`return (document.querySelector('#curves g path')?.getAttribute('d') ?? '').split('L').length`)); if (!s.session.solving || Date.now() - t0 > 240000) break; await sleep(60); }
  const v = await app.js('return { ...revlab.view.stats, now: performance.now() }');
  note(`K20A2 solved in ${((Date.now() - t0) / 1000).toFixed(1)} s with the sound on, ${[...said].join(' | ')}`);
  checkMax('underruns during Solve with the engine running', s.audio.underruns - u0, 0);
  checkMin('viewport frame rate during Solve', v.frames / ((v.now - v.since_ms) / 1000), 30, ' fps');
  checkMax('longest answer to the page during Solve', slow, 250, ' ms');
  checkMin('steps in which the graph filled up', pts.size, 8);
  checkTrue('status words as in the spec', said.has('Solving, # rpm') && said.has('Solving fields, #%') && s.session.status === 'Solved');
  await sleep(600); await app.screenshot(shots + '/11-solved.png');
  await enter('SOLVE'); await enter('CR,10'); await click('#solve'); await sleep(900); want('button turns to Stop', (await app.text('#solve')) === 'Stop'); await click('#solve'); want('Stop', await until(async () => !(await st()).session.solving, 3)); await enter('SOLVE'); await sleep(500); await enter('STOP'); want('STOP', await until(async () => !(await st()).session.solving, 3)); n += 3;
  want('says so', (await st()).session.status.startsWith('Stopped')); await enter('BORE,80'); await sleep(200); want('stale', (await app.js(`return document.getElementById('status').textContent`)).startsWith('Model changed. Press Solve.')); n += 2;
  await click('#sound'); await sleep(300); want('sound off', !(await st()).session.sound); n++;
  verdict('Solve and Stop', n); n = 0;

  // ---- access ----
  const names = await app.js(`return [...document.querySelectorAll('button, input, canvas, [role=img], [role=log]')].filter((e) => !e.closest('[role=img]') || e.matches('[role=img]')).filter((e) => !(e.getAttribute('aria-label') || e.textContent.trim() || (e.id && document.querySelector('label[for="' + e.id + '"]')))).map((e) => e.outerHTML.slice(0, 80))`);
  for (const x of names) note('no name: ' + x);
  checkMax('controls without a name for a screen reader', names.length, 0);
  checkTrue('focus can be seen', await (async () => { await app.js(`document.getElementById('sound').focus()`); await app.key('\uE004', true); await app.key('\uE004', false); return app.js(`const b = document.activeElement; return b.id === 'solve' && b.matches(':focus-visible') && getComputedStyle(b).outlineStyle !== 'none'`); })());
  await until(async () => (await st()).engine?.fresh, 10); await app.run('await revlab.command("still 1")'); await sleep(4000);
  const a = (await st()).view.deg; await sleep(600); const b = (await st()).view.deg;
  checkMax('degrees an idling engine turns in 0.6 s with reduced motion set', Math.abs(a - b), 0);
  await app.run('await revlab.command("still 0")');
  checkTrue('no word "Demo" anywhere', await app.js(`return !/demo/i.test(document.documentElement.outerHTML)`));
  checkTrue('header length is called unvalidated', await app.js(`document.getElementById('part-headers').click(); return /unvalidated/i.test(document.getElementById('form').textContent)`));
} catch (e) { checkTrue(`no error (${e.message})`, false); }
await app.stop(); rmSync(file, { force: true });
finish();
