import { command, state } from './shell.js';
import { Viewport } from './viewport.js';

function el<T extends HTMLElement>(id: string): T {
  const e = document.getElementById(id);
  if (!e) throw new Error(`no element ${id}`);
  return e as T;
}
const view = new Viewport(el<HTMLCanvasElement>('view'));
view.run();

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
