import { command, state } from './shell.js';
import { Viewport } from './viewport.js';

function el<T extends HTMLElement>(id: string): T {
  const e = document.getElementById(id);
  if (!e) throw new Error(`no element ${id}`);
  return e as T;
}
const view = new Viewport(el<HTMLCanvasElement>('view'));
view.run();
void command('view engine');

// ---- engine ----
const preset = el<HTMLSelectElement>('preset'), run = el<HTMLButtonElement>('run'), gas = el('gas');
const throttle = el<HTMLInputElement>('throttle'), volume = el<HTMLInputElement>('volume'), status = el('status');
let running = false, held = false, message = '';

async function send(line: string): Promise<boolean> {
  const r = await command(line);
  message = 'error' in r ? String(r['error']) : '';
  return !message;
}
async function start(): Promise<void> {
  run.disabled = true;
  status.textContent = 'Starting…';
  await send(`volume ${Number(volume.value) / 100}`);
  running = await send(`engine ${preset.value}`);
  run.disabled = false;
}
async function stop(): Promise<void> { running = false; await send('sound off'); }
function pressed(on: boolean): void {
  if (on === held) return;
  held = on;
  gas.classList.toggle('on', on);
  if (running) void send(`throttle ${on ? 1 : Number(throttle.value) / 100}`);
}
run.addEventListener('click', () => void (running ? stop() : start()));
preset.addEventListener('change', () => { if (running) void start(); });
gas.addEventListener('pointerdown', (e) => { gas.setPointerCapture(e.pointerId); pressed(true); });
for (const t of ['pointerup', 'pointercancel', 'lostpointercapture'] as const) gas.addEventListener(t, () => pressed(false));
throttle.addEventListener('input', () => { el('throttle-out').textContent = `${throttle.value}%`; if (running && !held) void send(`throttle ${Number(throttle.value) / 100}`); });
volume.addEventListener('input', () => { el('volume-out').textContent = `${volume.value}%`; void send(`volume ${Number(volume.value) / 100}`); });
el('pull').addEventListener('click', () => { if (running) void send('pull'); });

// Space is the throttle everywhere except in a text field.
const typing = (e: Event): boolean => e.target instanceof HTMLInputElement && e.target.type !== 'range';
addEventListener('keydown', (e) => { if (e.code === 'Space' && !typing(e)) { e.preventDefault(); if (!e.repeat) pressed(true); } }, true);
addEventListener('keyup', (e) => { if (e.code === 'Space' && !typing(e)) { e.preventDefault(); pressed(false); } }, true);
addEventListener('blur', () => pressed(false));

async function show(): Promise<void> {
  const s = await state(), e = s.engine;
  run.textContent = running ? 'Stop engine' : 'Start engine';
  run.setAttribute('aria-pressed', String(running));
  el<HTMLButtonElement>('pull').disabled = !running;
  el('engine-name').textContent = e ? e.name : 'No engine running';
  el('rpm').textContent = e ? String(Math.round(e.rpm / 10) * 10) : '0';
  if (e) {
    el('needle').style.width = `${Math.min(100, (100 * e.rpm) / (1.05 * e.limit_rpm))}%`;
    el('red').style.width = `${100 - (100 * e.redline_rpm) / (1.05 * e.limit_rpm)}%`;
    el('torque').textContent = `${e.torque_Nm.toFixed(0)} N m, throttle ${Math.round(100 * e.throttle)}%${e.limiting ? ', rev limiter' : ''}`;
  } else { el('needle').style.width = '0'; el('torque').textContent = '\u00a0'; }
  const parts = [message, e?.note ?? '', s.audio.running && s.audio.underruns ? `${s.audio.underruns} gaps in the sound so far` : ''];
  if (!run.disabled) status.textContent = parts.filter(Boolean).join('. ') || (running && e ? `Sound thread at ${Math.round(100 * e.load)}% of one core` : '');
}
setInterval(() => void show().catch(console.error), 80);
void command('engines').then((r) => {
  for (const e of r['engines'] as { id: string; name: string }[]) preset.add(new Option(e.name, e.id));
});

// ---- self test ----
el('calc').addEventListener('click', async () => {
  const r = await command(`calc ${el<HTMLInputElement>('calc-x').value}`);
  el('calc-out').textContent = 'error' in r ? String(r['error']) : String(r['value']);
});
setInterval(() => {
  const s = view.stats, t = (performance.now() - s.since_ms) / 1000;
  if (s.frames) el('view-stats').textContent = `${(s.frames / t).toFixed(1)} fps, ${(s.transfer_ms / s.frames).toFixed(1)} ms transfer, ${(s.draw_ms / s.frames).toFixed(1)} ms draw`;
}, 500);

// The app tests drive the window through this.
Object.assign(window, { revlab: { command, state, view } });
