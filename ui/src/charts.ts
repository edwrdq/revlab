// The two graphs at the right. Plain SVG, sized to the room there is.
import type { Curve, Pressure, Results } from './shell.js';

const f1 = (v: number): string => v.toFixed(1);
const size = (box: HTMLElement): [number, number] => [Math.max(160, box.clientWidth), Math.max(80, box.clientHeight)];
const step = (top: number, list: number[]): number => list.find((s) => top / s <= 5) ?? list[list.length - 1]!;

export function drawCurves(box: HTMLElement, r: Results, stale: boolean): void {
  const [w, h] = size(box), all = [r.now, r.before].filter((c) => c.rpm.length);
  const top = Math.max(100, ...all.flatMap((c) => [...c.hp, ...c.tq])) * 1.08, st = step(top, [20, 50, 100, 200, 400, 1000]), max = Math.ceil(top / st) * st;
  const rmax = Math.max(7000, ...all.map((c) => c.limit ?? 0)), X = (v: number): number => 38 + (v - 1000) / (rmax - 1000) * (w - 50), Y = (v: number): number => h - 28 - v / max * (h - 40);
  const path = (c: Curve, k: 'hp' | 'tq', look: string): string => c.rpm.length > 1 ? `<path d="${c.rpm.map((x, i) => `${i ? 'L' : 'M'}${f1(X(x))} ${f1(Y(c[k][i]!))}`).join('')}" fill="none" ${look}/>` : '';
  let s = '';
  for (let v = 0; v <= max; v += st) s += `<line x1="38" x2="${w - 12}" y1="${f1(Y(v))}" y2="${f1(Y(v))}" stroke="#a9b0b6" stroke-dasharray="1 3"/><text x="33" y="${f1(Y(v) + 5)}" text-anchor="end">${v}</text>`;
  for (let v = 2000; v <= rmax; v += rmax > 9500 ? 2000 : 1000) s += `<text x="${f1(X(v))}" y="${h - 8}" text-anchor="middle">${v / 1000}k</text>`;
  s += `<path d="M38 12V${h - 28}H${w - 12}" fill="none" stroke="#000"/>`;
  s += path(r.before, 'hp', 'stroke="#a00000" stroke-dasharray="5 4"') + path(r.before, 'tq', 'stroke="#0a2a8a" stroke-dasharray="5 4"');
  s += `<g${stale ? ' class="old"' : ''}>${path(r.now, 'tq', 'stroke="#0a2a8a" stroke-width="2"')}${path(r.now, 'hp', 'stroke="#a00000" stroke-width="2"')}</g>`;
  box.innerHTML = `<svg viewBox="0 0 ${w} ${h}">${s}</svg>`;
  const n = r.now;
  box.setAttribute('aria-label', n.peak_hp ? `Power and torque by rpm. Peak ${n.peak_hp.toFixed(0)} hp at ${n.peak_hp_rpm} rpm and ${n.peak_tq?.toFixed(0)} lb-ft at ${n.peak_tq_rpm} rpm.` : 'Power and torque by rpm. Empty until Solve has run.');
}

export function drawPressure(box: HTMLElement, p: Pressure): (deg: number) => void {
  const [w, h] = size(box), top0 = Math.max(10, ...p.curves.flat()) * 1.04, st = step(top0, [5, 10, 20, 40, 50, 100]), top = Math.ceil(top0 / st) * st;
  const X = (a: number): number => 38 + a / p.cycle * (w - 50), Y = (v: number): number => h - 26 - v / top * (h - 40);
  let s = '';
  for (let v = 0; v <= top; v += st) s += `<line x1="38" x2="${w - 12}" y1="${f1(Y(v))}" y2="${f1(Y(v))}" stroke="#a9b0b6" stroke-dasharray="1 3"/><text x="33" y="${f1(Y(v) + 5)}" text-anchor="end">${v}</text>`;
  for (let a = 0; a <= p.cycle; a += p.cycle > 720 ? 270 : 180) s += `<text x="${f1(Math.min(w - 16, X(a)))}" y="${h - 8}" text-anchor="middle">${a}</text>`;
  s += `<path d="M38 12V${h - 26}H${w - 12}" fill="none" stroke="#000"/>`;
  const curve = (c: number[], look: string): string => `<path d="${c.map((v, i) => `${i ? 'L' : 'M'}${f1(X(p.cycle * i / (c.length - 1)))} ${f1(Y(v))}`).join('')}" fill="none" ${look}/>`;
  p.curves.forEach((c, i) => { if (i !== p.chosen) s += curve(c, 'stroke="#7f8b96"'); });
  const red = p.curves[p.chosen]; if (red) s += curve(red, 'stroke="#a00000" stroke-width="2"');
  box.innerHTML = `<svg viewBox="0 0 ${w} ${h}">${s}</svg><div id="cursor"></div>`;
  box.setAttribute('aria-label', red ? `Pressure in every cylinder over one cycle. The chosen one peaks at ${Math.max(...red).toFixed(0)} bar.` : 'Pressure in every cylinder over one cycle. Empty until the engine has run.');
  const line = box.querySelector<HTMLElement>('#cursor')!; line.hidden = !p.curves.length;
  return (deg) => { line.style.transform = `translateX(${f1(X(deg))}px)`; };
}
