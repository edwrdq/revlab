import { appWindow, ask, command, pickFile, state, type Form, type LogLine, type Pressure, type Results, type State } from './shell.js';
import { drawCurves, drawPressure } from './charts.js';
import { ModelForm } from './form.js';
import { Viewport } from './viewport.js';

function el<T extends HTMLElement>(id: string): T {
  const e = document.getElementById(id);
  if (!e) throw new Error(`no element ${id}`);
  return e as T;
}
const view = new Viewport(el('screen'), el<HTMLCanvasElement>('view'), el<HTMLCanvasElement>('over'));
view.run();
let last: State | null = null;

// `run` is typed, `do` is done with the mouse; both end up in the log as the same command.
async function send(line: string, typed = false): Promise<Record<string, unknown>> {
  const r = await command(`${typed ? 'run' : 'do'} ${line}`);
  void show();
  return r;
}

// ---- menus ----
const menus = [...document.querySelectorAll<HTMLElement>('.menu')];
const items = (m: HTMLElement): HTMLButtonElement[] => [...m.querySelectorAll<HTMLButtonElement>('.list button')];
function open(menu: HTMLElement | null, focus = false): void {
  for (const m of menus) {
    const on = m === menu;
    m.firstElementChild!.setAttribute('aria-expanded', String(on));
    m.querySelector<HTMLElement>('.list')!.hidden = !on;
    if (on && focus) items(m)[0]?.focus();
  }
}
menus.forEach((m, k) => {
  const head = m.firstElementChild as HTMLButtonElement, isOpen = (): boolean => head.getAttribute('aria-expanded') === 'true';
  head.addEventListener('click', () => open(isOpen() ? null : m));
  head.addEventListener('pointerenter', () => { if (menus.some((x) => x !== m && x.firstElementChild!.getAttribute('aria-expanded') === 'true')) open(m); });
  m.querySelector('.list')!.addEventListener('click', () => { open(null); });
  m.addEventListener('keydown', (e) => {
    const list = items(m), i = list.indexOf(document.activeElement as HTMLButtonElement);
    if (e.key === 'Escape') { open(null); head.focus(); }
    else if (e.key === 'ArrowDown') { if (!isOpen()) open(m); list[(i + 1) % list.length]?.focus(); }
    else if (e.key === 'ArrowUp' && isOpen()) list[(i + list.length - 1) % list.length]?.focus();
    else if (e.key === 'ArrowRight' || e.key === 'ArrowLeft') { const n = menus[(k + (e.key === 'ArrowRight' ? 1 : menus.length - 1)) % menus.length]!; if (isOpen()) open(n, true); else (n.firstElementChild as HTMLElement).focus(); }
    else return;
    e.preventDefault();
  });
});
document.addEventListener('pointerdown', (e) => { if (!(e.target as Element).closest('.menu')) open(null); });

// ---- files ----
async function openFile(): Promise<void> { const p = await pickFile(); if (p) { await command(`open ${p}`); void show(); } }
async function save(as: boolean): Promise<boolean> {
  let p = last?.session.file ?? '';
  if (as || !p) p = (await pickFile((p.split('/').pop() || (last?.session.title ?? 'engine').replace(/[^\w.\- ]+/g, 'x')).replace(/(\.revlab)?$/, '.revlab'))) ?? '';
  if (!p) return false;
  const r = await command(`save ${p}`); void show();
  return !('error' in r);
}
function copy(text: string): boolean {
  const t = document.createElement('textarea'); t.value = text; t.style.position = 'fixed'; t.style.opacity = '0';
  const at = document.activeElement as HTMLElement | null;
  document.body.append(t); t.select(); const ok = document.execCommand('copy'); t.remove(); at?.focus();
  return ok;
}
const on = (id: string, f: () => unknown): void => el(id).addEventListener('click', () => void f());
on('file-new', () => send('NEW'));
on('file-open', openFile);
on('file-save', () => save(false));
on('file-save-as', () => save(true));
on('file-copy', () => { copy(last?.session.code ?? ''); return send('SHARE'); });
on('file-clear', () => send('CLEAR'));
on('file-close', () => appWindow.close());
on('help-commands', () => send('HELP'));
on('help-test', () => el<HTMLDialogElement>('self-test').showModal());
on('help-about', () => el<HTMLDialogElement>('about').showModal());
for (const b of document.querySelectorAll<HTMLButtonElement>('dialog .shut')) b.addEventListener('click', () => b.closest('dialog')!.close());
void ask<{ engines: { id: string; name: string }[] }>('engines').then((r) => {
  for (const e of r.engines) {
    const b = document.createElement('button');
    b.className = 'flat'; b.id = `example-${e.id}`; b.textContent = e.name; b.setAttribute('role', 'menuitem');
    b.addEventListener('click', () => void send(`EXAMPLE,${e.id}`));
    el('examples').append(b);
  }
});

// ---- window ----
on('minimise', () => appWindow.minimize());
on('maximise', () => appWindow.toggleMaximize());
on('close', () => appWindow.close());
const askClose = el<HTMLDialogElement>('ask-close');
void appWindow.onCloseRequested(async (e) => { if ((await state()).session.dirty) { e.preventDefault(); if (!askClose.open) askClose.showModal(); } });
on('ask-save', async () => { if (await save(false)) await appWindow.destroy(); });
on('ask-discard', () => appWindow.destroy());
on('ask-cancel', () => askClose.close());

// ---- engine ----
const rev = el<HTMLButtonElement>('rev'), pedal = el<HTMLInputElement>('pedal'), brake = el<HTMLInputElement>('brake');
let held = false;
function pressed(down: boolean): void {
  if (down === held) return;
  held = down; rev.classList.toggle('down', down);
  void command(`throttle ${down ? 1 : Number(pedal.value) / 100}`);  // let go, it returns to where the slider stands
}
rev.addEventListener('pointerdown', (e) => { rev.setPointerCapture(e.pointerId); pressed(true); });
for (const t of ['pointerup', 'pointercancel', 'lostpointercapture', 'blur'] as const) rev.addEventListener(t, () => pressed(false));
// The space bar revs too, unless it belongs to a button or a field.
const free = (e: Event): boolean => !(e.target instanceof HTMLInputElement && e.target.type !== 'range') && (!(e.target instanceof HTMLButtonElement) || e.target === rev) && !document.querySelector('dialog[open]');
addEventListener('keydown', (e) => { if ((e.code === 'Space' || (e.code === 'Enter' && e.target === rev)) && free(e)) { e.preventDefault(); if (!e.repeat) pressed(true); } }, true);
addEventListener('keyup', (e) => { if ((e.code === 'Space' || (e.code === 'Enter' && e.target === rev)) && free(e)) { e.preventDefault(); pressed(false); } }, true);
addEventListener('blur', () => pressed(false));
on('sound', () => send(`SOUND,${last?.session.sound ? 'OFF' : 'ON'}`));
// ---- driving ----
pedal.addEventListener('input', () => { if (!held) void send(`THROTTLE,${pedal.value}`); });
brake.addEventListener('input', () => void send(`BRAKE,${brake.value}`));
const cooling = (on_: boolean): void => { el('cooling-tools').hidden = !on_; el('cooling').setAttribute('aria-expanded', String(on_)); };
on('cooling', () => cooling(el('cooling-tools').hidden));
el('cooling-menu').addEventListener('keydown', (e) => { if (e.key === 'Escape') { cooling(false); el('cooling').focus(); } });
for (const b of document.querySelectorAll<HTMLButtonElement>('[data-fan]')) b.addEventListener('click', () => void send(`FAN,${b.dataset['fan']}`));
on('start-cold', () => send('START,COLD')); on('start-warm', () => send('START,WARM'));
const stand = (['air', 'radiator', 'thermostat', 'warmup'] as const).map((id) => ({ id, field: el<HTMLInputElement>(`s-${id}`) }));
for (const { id, field: f } of stand) {          // a number counts when it is entered or left, as in the form
  const done = (): void => { if (!f.dataset['draft']) return; const v = f.value.trim(); if (v) { delete f.dataset['draft']; void send(`${id.toUpperCase()},${v}`); } else setTimeout(() => { if (!f.value.trim()) delete f.dataset['draft']; }, 150); };
  f.addEventListener('input', () => { f.dataset['draft'] = '1'; }); f.addEventListener('focus', () => f.select()); f.addEventListener('blur', done);
  f.addEventListener('keydown', (e) => { if (e.key === 'Enter') done(); if (e.key === 'Escape') delete f.dataset['draft']; });
}
const words = { '': '', cold: ', cold', warn: ', watch it', hot: ', danger' };
function showDrive(s: State): void {
  const q = s.session, g = s.engine?.gauges ?? [], box = el('gauges');
  while (box.children.length < g.length) { const d = document.createElement('div'); d.className = 'gauge in'; d.append(document.createElement('span'), document.createElement('b')); box.append(d); }
  g.forEach((x, k) => {
    const d = box.children[k] as HTMLElement, b = d.children[1]!, t = `${x.name} ${x.v}${x.unit === '%' ? '' : ' '}${x.unit}${words[x.state]}`;
    if (d.title === t) return;
    d.title = t; d.id = `g-${x.id}`; d.className = `gauge in ${x.state}`; d.children[0]!.textContent = x.name;
    const unit = document.createElement('i'); unit.textContent = x.unit === '%' ? '%' : ` ${x.unit}`; b.replaceChildren(x.v, unit);
  });
  text('why', s.engine?.why || '\u00a0');
  if (!held && !pedal.matches(':active')) pedal.value = String(Math.round(100 * q.throttle));
  if (!brake.matches(':active')) brake.value = String(Math.round(100 * q.brake));
  text('pedal-value', `${Math.round(100 * q.throttle)}%`); text('brake-value', `${Math.round(100 * q.brake)}%`);
  const now = { air: q.air_C, radiator: Math.round(100 * q.radiator), thermostat: q.thermostat_C, warmup: q.warmup };
  for (const { id, field: f } of stand) if (!f.dataset['draft'] && f.value !== String(now[id])) f.value = String(now[id]);
  for (const b of document.querySelectorAll<HTMLButtonElement>('[data-fan]')) b.setAttribute('aria-pressed', String(b.dataset['fan'] === q.fan));
}
on('solve', () => send(last?.session.solving ? 'STOP' : 'SOLVE'));
const calm = matchMedia('(prefers-reduced-motion: reduce)'), tellCalm = (): void => void command(`still ${calm.matches ? 1 : 0}`);
calm.addEventListener('change', tellCalm); tellCalm();

// ---- viewport ----
const modes = [...document.querySelectorAll<HTMLButtonElement>('[data-plot]')];
for (const b of modes) b.addEventListener('click', () => void send(`PLOT,${b.dataset['plot']}`));
on('mesh', () => send(`MESH,${last?.view.mesh ? 'OFF' : 'ON'}`));
// the rendered view
const solidTools = el('solid-tools'), explode = el<HTMLInputElement>('explode'), paint = el<HTMLInputElement>('paint'), screen_ = el('screen');
on('shaded', () => send('SHADED'));
on('inside', () => send(`INSIDE,${last?.view.solid?.inside ? 'OFF' : 'ON'}`));
on('edges', () => send(`EDGES,${last?.view.solid?.edges ? 'OFF' : 'ON'}`));
explode.addEventListener('input', () => void send(`EXPLODE,${explode.value}`));
for (const b of document.querySelectorAll<HTMLButtonElement>('[data-finish]')) b.addEventListener('click', () => void send(`FINISH,${b.dataset['finish']}`));
paint.addEventListener('input', () => void send(`PAINT,${paint.value}`));
on('render', () => send('RENDER'));
on('save-picture', async () => { const p = await pickFile(`${(last?.session.title ?? 'engine').replace(/[^\w.\- ]+/g, 'x')}.png`); if (p) { await command(`solid png ${p}`); void show(); } });
on('zoom-in', () => command('solid zoom 1.25').then(show)); on('zoom-out', () => command('solid zoom 0.8').then(show));
on('reset-view', () => send('RESETVIEW'));
const orbit = (x: number, y: number): void => void command(`solid orbit ${x} ${y}`).then(show);
const isSolid = (): boolean => last?.view.solid !== undefined;
let grip: { x: number; y: number; moved: boolean } | null = null, owed = { x: 0, y: 0 }, turning = false;
async function follow(): Promise<void> {        // one turn at a time, with all that the mouse moved meanwhile
  if (turning) return; turning = true;
  while (owed.x || owed.y) { const o = owed; owed = { x: 0, y: 0 }; await command(`solid orbit ${(-0.4 * o.x).toFixed(2)} ${(0.4 * o.y).toFixed(2)}`); }
  turning = false; void show();
}
screen_.addEventListener('pointerdown', (e) => { if (isSolid() && e.button === 0) { grip = { x: e.clientX, y: e.clientY, moved: false }; screen_.setPointerCapture(e.pointerId); } });
screen_.addEventListener('pointermove', (e) => {
  if (!grip) return;
  const x = e.clientX - grip.x, y = e.clientY - grip.y; if (!grip.moved && Math.hypot(x, y) < 4) return;
  owed.x += x; owed.y += y; grip = { x: e.clientX, y: e.clientY, moved: true }; void follow();
});
screen_.addEventListener('pointerup', async (e) => {
  const g = grip; grip = null; if (!g || g.moved) return;
  const [x, y] = view.pixel(e), r = await command(`pick ${x} ${y}`), part = Number(r['part'] ?? -1); if (part >= 0) form.choose(part); await command(`solid select ${part}`); void show();
});
screen_.addEventListener('pointercancel', () => { grip = null; });
screen_.addEventListener('wheel', (e) => { if (isSolid()) { e.preventDefault(); void command(`solid zoom ${Math.exp(-0.0015 * e.deltaY).toFixed(4)}`).then(show); } }, { passive: false });
screen_.addEventListener('keydown', (e) => {
  if (!isSolid()) return;
  const step = 5; if (e.key === 'ArrowLeft') orbit(step, 0); else if (e.key === 'ArrowRight') orbit(-step, 0); else if (e.key === 'ArrowUp') orbit(0, step); else if (e.key === 'ArrowDown') orbit(0, -step);
  else if (e.key === '+' || e.key === '=') void command('solid zoom 1.25').then(show); else if (e.key === '-') void command('solid zoom 0.8').then(show); else return;
  e.preventDefault();
});
function showSolid(s: State): void {
  const v = s.view.solid; solidTools.hidden = el('look').hidden = !v; el('mesh').hidden = el('step').hidden = !!v; el('middle').classList.toggle('solid', !!v); el('middle').setAttribute('aria-label', v ? 'Solid model' : 'Section view'); view.solid = !!v;
  if (!v) return;
  const press = (e: Element, on_: boolean): void => e.setAttribute('aria-pressed', String(on_));
  press(el('shaded'), !v.inside && v.explode === 0 && !v.render); press(el('inside'), v.inside); press(el('edges'), v.edges); press(el('render'), v.render !== '');
  for (const b of document.querySelectorAll<HTMLButtonElement>('[data-finish]')) press(b, b.dataset['finish'] === v.finish);
  if (document.activeElement !== explode || !explode.matches(':active')) explode.value = String(v.explode);
  if (document.activeElement !== paint) paint.value = v.paint;
  el<HTMLButtonElement>('save-picture').disabled = v.render !== 'done';
}

const turn = (d: number): unknown => { if (!last) return; const n = last.view.units + 1, k = (last.view.show + d + n) % n; return send(`SHOW,${k || 'ALL'}`); };
on('prev', () => turn(-1));
on('next', () => turn(1));

// ---- session ----
const log = el('log'), field = el<HTMLInputElement>('command'), typed: string[] = [];
let at = 0;
field.addEventListener('keydown', (e) => {
  if (e.key === 'Enter') { const t = field.value.trim(); field.value = ''; if (t) { typed.push(t); at = typed.length; void send(t, true); } }
  else if (e.key === 'ArrowUp' && at > 0) { field.value = typed[--at]!; e.preventDefault(); }
  else if (e.key === 'ArrowDown' && at < typed.length) { field.value = typed[++at] ?? ''; e.preventDefault(); }
});

// ---- showing what is ----
const form = new ModelForm(el('tree'), el('form-name'), el('form'), (l) => void send(l), (part) => { if (isSolid()) void command(`solid select ${part}`).then(show); });
const seen = { log: -1, form: -1, result: -1, stale: false, pressure: '' };
let cursor: ((deg: number) => void) | null = null, results: Results | null = null, traces: Pressure | null = null, stateAt = 0, busy = false, again = false;
const text = (id: string, t: string): void => { const e = el(id); if (e.textContent !== t) e.textContent = t; };
const signed = (a: number, b: number): string => { const d = Math.round(a) - Math.round(b); return (d >= 0 ? '+' : '−') + Math.abs(d); };

function showResults(s: State): void {
  if (!results) return;
  const { now, before } = results, live = now.peak_hp !== undefined && now.peak_tq !== undefined;
  drawCurves(el('curves'), results, s.session.stale);
  text('hp', live ? now.peak_hp!.toFixed(0) : '–'); text('tq', live ? now.peak_tq!.toFixed(0) : '–');
  text('hp-change', live && before.peak_hp !== undefined ? signed(now.peak_hp!, before.peak_hp) : ''); text('tq-change', live && before.peak_tq !== undefined ? signed(now.peak_tq!, before.peak_tq) : '');
  text('curves-note', !now.rpm.length && !s.session.solving ? 'Press Solve to fill this graph.' : s.session.stale ? `Before the change: ${(now.title ?? '').split(',')[0]}.` : before.rpm.length ? 'Dashed is the solution before.' : '\u00a0');
}
async function show(): Promise<void> {
  if (busy) { again = true; return; }
  busy = true;
  try {
    const s = await state(); last = s; stateAt = performance.now();
    const q = s.session, v = s.view;
    text('title', q.title + (q.dirty ? ' *' : '')); text('status', q.status);
    text('sound', q.sound ? 'Sound on' : 'Sound off'); el('sound').setAttribute('aria-pressed', String(q.sound));
    text('solve', q.solving ? 'Stop' : 'Solve');
    for (const b of modes) b.setAttribute('aria-pressed', String(b.dataset['plot'] === v.plot));
    el('mesh').setAttribute('aria-pressed', String(v.mesh));
    text('shown', v.show ? `${v.unit_word} ${v.show}` : `All ${v.unit_word.toLowerCase()}s`);
    el('prev').setAttribute('aria-label', `Previous ${v.unit_word.toLowerCase()}`); el('next').setAttribute('aria-label', `Next ${v.unit_word.toLowerCase()}`);
    text('pressure-name', `${v.unit_word === 'Rotor' ? 'Chamber' : 'Cylinder'} pressure, bar, by ${v.unit_word === 'Rotor' ? 'shaft' : 'crank'} angle`);
    showSolid(s); showDrive(s); view.words(s);
    if (q.log_rev !== seen.log) {
      const r = await ask<{ lines: LogLine[]; rev: number }>('log'); seen.log = r.rev;
      log.replaceChildren(...r.lines.map((l) => { const d = document.createElement('div'); d.textContent = l.t || '\u00a0'; if (l.bad) d.className = 'bad'; return d; }));
      log.scrollTop = log.scrollHeight;
    }
    if (q.form_rev !== seen.form) { seen.form = q.form_rev; form.show(await ask<Form>('form')); }
    if (q.result_rev !== seen.result) { seen.result = q.result_rev; results = await ask<Results>('results'); showResults(s); }
    else if (q.stale !== seen.stale || q.solving) showResults(s);
    seen.stale = q.stale;
  } finally { busy = false; }
  if (again) { again = false; void show(); }
}
async function showPressure(): Promise<void> {
  traces = await ask<Pressure>('pressure');
  text('pressure-note', traces.note);
  cursor = drawPressure(el('pressure'), traces);
}
const failed = (e: unknown): void => console.error(e);
setInterval(() => void show().catch(failed), 80);
setInterval(() => void showPressure().catch(failed), 400);
void command('hello').then(() => show()).then(showPressure).catch(failed);
new ResizeObserver(() => { if (last) { view.words(last); showResults(last); } if (traces) cursor = drawPressure(el('pressure'), traces); }).observe(el('right'));
const tick = (): void => { if (last && cursor) { const v = last.view, c = traces?.cycle ?? 720; cursor((v.deg + v.deg_per_s * (performance.now() - stateAt) / 1000) % c); } requestAnimationFrame(tick); };
tick();

// ---- self test ----
on('calc', async () => {
  const r = await command(`calc ${el<HTMLInputElement>('calc-x').value}`);
  el('calc-out').textContent = 'error' in r ? String(r['error']) : String(r['value']);
});
setInterval(() => {
  const s = view.stats, t = (performance.now() - s.since_ms) / 1000;
  if (s.frames && el<HTMLDialogElement>('self-test').open) el('view-stats').textContent = `Picture ${s.w} × ${s.h}: ${(s.frames / t).toFixed(1)} fps, ${(s.transfer_ms / s.frames).toFixed(1)} ms to fetch, ${(s.draw_ms / s.frames).toFixed(1)} ms to draw.`;
}, 500);

// The app tests drive the window through this.
Object.assign(window, { revlab: { command, state, view } });
