// Records every preset in the real window, with the picture moving: idle, a middle speed, redline and a throttle lift.
// Writes wav files, block times and a table.   node tests/app/record.mjs <folder> [preset...]
import { execFileSync } from 'node:child_process';
import { mkdirSync, writeFileSync } from 'node:fs';
import { resolve } from 'node:path';
import { App, note, root, sleep } from './driver.mjs';

const dir = resolve(process.argv[2] ?? 'sounds/now'), only = process.argv.slice(3);
mkdirSync(dir, { recursive: true });
// folded harmonics fall 0.4 of the way between the true ones at these speeds
const aliasSpeed = (rpm, deg) => { const c = 6 * rpm / deg, k = Math.floor(48000 / c); return 48000 / (k + 0.4) * deg / 6; };
const app = await App.start();
const engine = () => app.run('const s = await revlab.state(); return { ...s.engine, audio: s.audio };');
const cmd = (l) => app.run('return revlab.command(args[0])', l);
const rows = [];
try {
  await sleep(500);
  const ids = (await cmd('engines')).engines.map((e) => e.id).filter((i) => !only.length || only.includes(i));
  await cmd('volume 0.01');
  for (const id of ids) {
    const r = await cmd(`engine ${id}`);
    if (r.error) { note(`${id}: ${r.error}`); continue; }
    await sleep(3000);
    let e = await engine();
    const deg = e.cycle_deg ?? 720, mid = aliasSpeed(0.5 * e.redline_rpm, deg), top = aliasSpeed(e.redline_rpm, deg);
    for (const [name, lines, settle, secs, rpm] of [['idle', ['throttle 0'], 2, 6, 0], ['mid', ['throttle 1', `hold ${mid}`], 2, 6, mid], ['redline', ['throttle 1', `hold ${top}`], 2, 6, top], ['lift', [], 0, 4, 0]]) {
      for (const l of lines) await cmd(l);
      await sleep(settle * 1000);
      await app.js('revlab.view.reset()');
      const g0 = (await engine()).coarseness;
      await cmd('record 60');
      if (name === 'lift') { await sleep(500); await cmd('hold 0'); await cmd('throttle 0'); }
      await sleep(secs * 1000);
      const t = await cmd(`record stop ${dir}/${id}-${name}`);
      const v = await app.js('return { ...revlab.view.stats, now: performance.now() }');
      e = await engine();
      const heard = execFileSync(root + 'build/revlab-tool', ['listen', `${dir}/${id}-${name}.wav`, ...(rpm ? [String(rpm), String(deg)] : [])]).toString().trim();
      const row = { id, name, rpm: Math.round(rpm || e.rpm), grid: e.coarseness, rebuilt: e.coarseness !== g0, load: t.mean_ms / t.block_ms, p99: t.p99_ms / t.block_ms, worst: t.max_ms / t.block_ms, ring_low: t.ring_low_ms, gaps: t.gaps, fps: v.frames / ((v.now - v.since_ms) / 1000), heard };
      rows.push(row);
      note(`${id} ${name} ${row.rpm} rpm, grid ${row.grid}${row.rebuilt ? ' REBUILT' : ''}: block mean ${(100 * row.load).toFixed(0)}%, p99 ${(100 * row.p99).toFixed(0)}%, worst ${(100 * row.worst).toFixed(0)}% of real time, ring low ${row.ring_low.toFixed(1)} ms, ${row.gaps} gaps, ${row.fps.toFixed(0)} fps | ${heard}`);
    }
  }
} catch (e) { note(`error: ${e.message}`); }
writeFileSync(`${dir}/table.json`, JSON.stringify(rows, null, 1));
await app.stop();
process.exit(0);
