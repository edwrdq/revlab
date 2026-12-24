// Builds the packages with scripts/package.sh and tries them as installed: the program from the .deb laid over /usr in a view
// of the file system that only this test sees (bubblewrap), so nothing on this computer changes, and the AppImage as it is.
// The source folder is hidden from the first one. Sound at 1% volume, window on a hidden screen.
import { execFileSync, spawnSync } from 'node:child_process';
import { chmodSync, existsSync, mkdirSync, mkdtempSync, readFileSync, readdirSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';

const root = new URL('../../', import.meta.url).pathname;
const work = mkdtempSync(tmpdir() + '/revlab-package-'); process.on('exit', () => rmSync(work, { recursive: true, force: true }));
const line = (ok, name, detail) => { console.log(`  ${ok ? 'PASS' : 'FAIL'}  ${name}  ${detail}`); if (!ok) process.exitCode = 1; return ok; };
if (process.argv[2] !== 'try') {
  const b = spawnSync(root + 'scripts/package.sh', { encoding: 'utf8', maxBuffer: 1 << 28 });
  if (!line(b.status === 0, 'packages build', `measured exit code ${b.status}, limit 0`)) { console.log((b.stdout + b.stderr).split('\n').slice(-15).map((l) => '        ' + l).join('\n')); process.exit(1); }
  const in_ = (d, end) => root + d + '/' + readdirSync(root + d).find((f) => f.endsWith(end));
  const deb = in_('src-tauri/target/release/bundle/deb', '.deb'), image = in_('src-tauri/target/release/bundle/appimage', '.AppImage');
  for (const f of [deb, image]) console.log(`        ${f.split('/').pop()}, ${(readFileSync(f).length / 1e6).toFixed(1)} MB`);
  mkdirSync(work + '/pkg'); execFileSync('sh', ['-c', 'cd "$1" && ar x "$2" && tar xf data.tar.* -C pkg', 'sh', work, deb]);
  line(!readFileSync(work + '/pkg/usr/bin/revlab').includes(process.env.HOME), 'no path of this computer in the program', 'measured by search, limit none');
  writeFileSync(work + '/installed', `#!/bin/sh\nexec bwrap --dev-bind / / --overlay-src /usr --overlay-src '${work}/pkg/usr' --ro-overlay /usr --tmpfs '${root}' --chdir / /usr/bin/revlab "$@"\n`); chmodSync(work + '/installed', 0o755);
  for (const [name, app] of [['installed from the .deb', work + '/installed'], ['AppImage', image]]) {
    const r = spawnSync(process.execPath, [new URL(import.meta.url).pathname, 'try', name], { encoding: 'utf8', env: { ...process.env, REVLAB_APP: app, REVLAB_DIALOG: `${work}/${name[0]}.png` } });
    process.stdout.write(r.stdout); process.stderr.write(r.stderr); if (r.status) process.exitCode = 1;
  }
} else {
  const { App, checkMax, checkMin, checkTrue, finish, note, sleep } = await import('./driver.mjs'), name = process.argv[3], file = process.env.REVLAB_DIALOG;
  try {
    const app = await App.start(), st = () => app.run('return await revlab.state()'), cmd = (l) => app.run('return revlab.command(args[0])', l);
    const until = async (f, s) => { const t = Date.now(); while (Date.now() - t < 1000 * s) { if (await f()) return true; await sleep(100); } return false; };
    try {
      await sleep(1500); await cmd('run VOLUME,1'); await cmd('run EXAMPLE,k20a2');
      const list = (await cmd('engines')).engines; checkMin(`${name}: engines it offers`, list.length, 15);
      await cmd('run SOUND,ON'); await until(async () => { const s = await st(); return s.engine?.fresh && s.audio.running; }, 20); await sleep(1000);
      const u = (await st()).audio.underruns; await cmd('throttle 1'); await sleep(1500); const high = (await st()).engine.rpm; await cmd('throttle 0'); await sleep(3000); const s = await st();
      checkMin(`${name}: rpm after 1.5 s of full throttle`, high, 5000); checkMax(`${name}: underruns`, s.audio.underruns - u, 0); await cmd('run SOUND,OFF');
      await cmd('run SOLVE'); await sleep(500); checkTrue(`${name}: Solve ends`, await until(async () => !(await st()).session.solving, 240)); const r = (await cmd('results')).now; note(`K20A2 ${r.peak_hp?.toFixed(1)} hp at ${r.peak_hp_rpm?.toFixed(0)} rpm`); checkTrue(`${name}: with a result`, r.peak_hp > 100 && (await st()).session.status === 'Solved');
      await cmd('run PLOT,SOLID'); await until(async () => (await st()).view.solid?.fresh, 10); await cmd('run RENDER'); checkTrue(`${name}: Render ends`, await until(async () => (await st()).view.solid.render === 'done', 60));
      await until(() => app.js(`return !document.getElementById('save-picture').disabled`), 5); await app.click('#save-picture'); checkTrue(`${name}: picture saved`, await until(async () => existsSync(file), 5) && readFileSync(file).subarray(1, 4).toString() === 'PNG');
    } finally { await app.stop(); }
  } catch (e) { checkTrue(`${name}: no error (${e.message})`, false); }
  finish();
}
