// Asks the core for indexed frames, expands them through the palette and puts them on a canvas. The words, the legend and
// the axes are drawn on a second canvas above it.
import { frame, type State } from './shell.js';

export interface ViewStats { frames: number; transfer_ms: number; draw_ms: number; since_ms: number; w: number; h: number }
const BAND = ['#0018ff', '#0090ff', '#00e0ff', '#00f0a0', '#10e010', '#a8f000', '#ffee00', '#ff9000', '#ff1000'];
const FONT = 'Arial, Helvetica, "Liberation Sans", sans-serif';

export class Viewport {
  readonly stats: ViewStats = { frames: 0, transfer_ms: 0, draw_ms: 0, since_ms: performance.now(), w: 0, h: 0 };
  private readonly ctx: CanvasRenderingContext2D;
  private image: ImageData;
  private out: Uint32Array;
  private readonly lut = new Uint32Array(256);

  solid = false;                                 // the rendered view is 540 lines high at most, and scaled up

  constructor(private readonly box: HTMLElement, private readonly canvas: HTMLCanvasElement, private readonly over: HTMLCanvasElement) {
    const ctx = canvas.getContext('2d', { alpha: false });
    if (!ctx) throw new Error('no 2D canvas');
    this.ctx = ctx;
    this.image = ctx.createImageData(canvas.width, canvas.height);
    this.out = new Uint32Array(this.image.data.buffer);
  }
  reset(): void { Object.assign(this.stats, { frames: 0, transfer_ms: 0, draw_ms: 0, since_ms: performance.now() }); }

  private fit(): void {
    let w = Math.max(64, Math.min(2000, this.box.clientWidth)), h = Math.max(64, Math.min(1400, this.box.clientHeight));
    if (this.solid && h > 540) { w = Math.round(w * 540 / h); h = 540; }
    if (w === this.canvas.width && h === this.canvas.height) return;
    this.canvas.width = w; this.canvas.height = h;
    this.image = this.ctx.createImageData(w, h);
    this.out = new Uint32Array(this.image.data.buffer);
  }
  async draw(): Promise<void> {
    this.fit();
    const { width, height } = this.canvas, t0 = performance.now();
    const b = new Uint8Array(await frame(width, height));
    const t1 = performance.now();
    if (b.length !== 768 + width * height) return;
    for (let i = 0; i < 256; i++) this.lut[i] = 0xff000000 | (b[3 * i + 2]! << 16) | (b[3 * i + 1]! << 8) | b[3 * i]!;
    const { out, lut } = this;
    for (let i = 0, n = out.length; i < n; i++) out[i] = lut[b[768 + i]!]!;
    this.ctx.putImageData(this.image, 0, 0);
    this.stats.frames++; this.stats.w = width; this.stats.h = height;
    this.stats.transfer_ms += t1 - t0;
    this.stats.draw_ms += performance.now() - t1;
  }
  run(): void {
    const loop = async (): Promise<void> => {
      try { await this.draw(); } catch (e) { console.error(e); }
      requestAnimationFrame(() => void loop());
    };
    void loop();
  }

  // Where on the drawn picture the mouse is.
  pixel(e: MouseEvent): [number, number] { const r = this.canvas.getBoundingClientRect(); return [Math.floor((e.clientX - r.left) / r.width * this.canvas.width), Math.floor((e.clientY - r.top) / r.height * this.canvas.height)]; }

  words(s: State): void {
    const v = s.view, w = this.box.clientWidth, h = this.box.clientHeight, d = Math.min(2, devicePixelRatio || 1);
    if (this.over.width !== Math.round(w * d) || this.over.height !== Math.round(h * d)) { this.over.width = Math.round(w * d); this.over.height = Math.round(h * d); }
    const g = this.over.getContext('2d'); if (!g) return;
    g.setTransform(d, 0, 0, d, 0, 0); g.clearRect(0, 0, w, h);
    g.textBaseline = 'middle'; g.textAlign = 'left'; g.fillStyle = '#fff'; g.font = `14px ${FONT}`;
    const top = v.levels[9] ?? 0, num = (x: number): string => top >= 1000 ? String(Math.round(x / 10) * 10) : top >= 20 ? String(Math.round(x)) : x.toFixed(1);
    g.fillText(v.unit ? `${v.name}, ${v.unit}` : v.name, 12, 18);
    g.font = `13px ${FONT}`;
    if (v.min !== undefined && v.max !== undefined && w > 560) g.fillText(`min ${num(v.min)}   max ${num(v.max)}`, 168, 18);
    if (v.levels.length) {
      const b = Math.max(14, Math.min(24, Math.floor((h - 124) / 9)));  // lower in a small window, so that the axes fit below
      BAND.slice().reverse().forEach((c, i) => { g.fillStyle = c; g.fillRect(12, 44 + b * i, 22, b); });
      g.fillStyle = '#fff'; v.levels.forEach((x, i) => g.fillText(num(x), 42, 44 + b * (9 - i)));
    }
    g.textAlign = 'right';
    const rpm = s.engine && s.engine.fresh ? `${Math.round(s.engine.rpm / 10) * 10} rpm` : '';
    g.fillText(rpm ? (w > 560 ? `${rpm}, shown at 1/20 speed` : rpm) : '', w - 12, 18);
    this.wrap(g, v.foot, w - 12, h - 14, w - 90);
    g.textAlign = 'center';
    const kx = v.w ? w / v.w : 1, ky = v.h ? h / v.h : 1;
    for (const l of v.labels) g.fillText(l.t, l.x * kx, l.y * ky);
    const ax = v.solid ? 44 : 30, ay = h - ax;
    const a = v.solid?.axes ?? [1, 0, 0, 1, -0.43, -0.4];
    for (const [n, dx, dy, c] of [['X', 30 * a[0]!, -30 * a[1]!, '#ff4040'], ['Y', 30 * a[2]!, -30 * a[3]!, '#30e030'], ['Z', 30 * a[4]!, -30 * a[5]!, '#50a0ff']] as const) {
      g.strokeStyle = g.fillStyle = c; g.lineWidth = 2; g.beginPath(); g.moveTo(ax, ay); g.lineTo(ax + dx, ay + dy); g.stroke();
      g.fillText(n, ax + dx * 1.32, ay + dy * 1.32);
    }
    this.box.setAttribute('aria-label', `${v.solid ? 'The engine as a solid model.' : 'Section through the engine.'} ${v.name}${v.max !== undefined && v.min !== undefined ? `, ${num(v.min)} to ${num(v.max)} ${v.unit}` : ''}. ${rpm} ${v.foot}`);
  }
  private wrap(g: CanvasRenderingContext2D, t: string, x: number, y: number, room: number): void {
    const lines: string[] = [];
    let line = '';
    for (const s of t.split(/(?<=\. )/)) { if (line && g.measureText(line + s).width > room) { lines.push(line); line = ''; } line += s; }
    if (line) lines.push(line);
    lines.forEach((l, i) => g.fillText(l.trim(), x, y - 17 * (lines.length - 1 - i)));
  }
}
