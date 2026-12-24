// Asks the core for indexed frames, expands them through the palette and puts them on a canvas.
import { frame } from './shell.js';

export interface ViewStats { frames: number; transfer_ms: number; draw_ms: number; since_ms: number }

export class Viewport {
  readonly stats: ViewStats = { frames: 0, transfer_ms: 0, draw_ms: 0, since_ms: performance.now() };
  private readonly ctx: CanvasRenderingContext2D;
  private readonly image: ImageData;
  private readonly out: Uint32Array;
  private readonly lut = new Uint32Array(256);

  constructor(private readonly canvas: HTMLCanvasElement) {
    const ctx = canvas.getContext('2d', { alpha: false });
    if (!ctx) throw new Error('no 2D canvas');
    this.ctx = ctx;
    this.image = ctx.createImageData(canvas.width, canvas.height);
    this.out = new Uint32Array(this.image.data.buffer);
  }
  reset(): void { Object.assign(this.stats, { frames: 0, transfer_ms: 0, draw_ms: 0, since_ms: performance.now() }); }

  async draw(): Promise<void> {
    const { width, height } = this.canvas;
    const t0 = performance.now();
    const b = new Uint8Array(await frame(width, height));
    const t1 = performance.now();
    if (b.length !== 768 + width * height) return;
    for (let i = 0; i < 256; i++) this.lut[i] = 0xff000000 | (b[3 * i + 2]! << 16) | (b[3 * i + 1]! << 8) | b[3 * i]!;
    const { out, lut } = this;
    for (let i = 0, n = out.length; i < n; i++) out[i] = lut[b[768 + i]!]!;
    this.ctx.putImageData(this.image, 0, 0);
    this.stats.frames++;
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
}
