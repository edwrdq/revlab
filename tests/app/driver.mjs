// A small WebDriver client for the real app, on WebKitWebDriver. No packages needed.
import { spawn } from 'node:child_process';
import { existsSync, mkdtempSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { fileURLToPath } from 'node:url';

export const root = fileURLToPath(new URL('../../', import.meta.url));
export const appPath = process.env.REVLAB_APP ?? root + 'src-tauri/target/release/revlab';
export const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

let passed = 0, failed = 0;
function line(ok, name, detail) { console.log(`  ${ok ? 'PASS' : 'FAIL'}  ${name}  ${detail}`); ok ? passed++ : failed++; }
export const checkMax = (n, v, lim, u = '') => line(v <= lim, n, `measured ${+(+v).toPrecision(6)}${u}, limit <= ${lim}${u}`);
export const checkMin = (n, v, lim, u = '') => line(v >= lim, n, `measured ${+(+v).toPrecision(6)}${u}, limit >= ${lim}${u}`);
export const checkTrue = (n, ok) => line(!!ok, n, `measured ${ok ? 'yes' : 'no'}, limit yes`);
export const note = (s) => console.log('        ' + s);
export const finish = () => process.exit(failed || !passed ? 1 : 0);

// The window opens on a hidden screen of its own where KDE's compositor is installed, so nobody loses the use of their
// desktop. REVLAB_SHOW=1 opens it on the real screen. The compositor gets its own settings folder and message bus, so it
// can't touch those of the running desktop.
async function hiddenScreen() {
  if (process.env.REVLAB_SHOW || !process.env.XDG_RUNTIME_DIR) return null;
  const socket = `revlab-test-${process.pid}`, home = mkdtempSync(tmpdir() + '/revlab-kwin-');
  const p = spawn('dbus-run-session', ['--', 'kwin_wayland', '--virtual', '--width', '1600', '--height', '1000', '--socket', socket, '--no-lockscreen', '--no-global-shortcuts', '--no-kactivities'],
    { stdio: 'ignore', detached: true, env: { ...process.env, XDG_CONFIG_HOME: home, XDG_CACHE_HOME: home, XDG_DATA_HOME: home, WAYLAND_DISPLAY: '', DISPLAY: '' } });
  let gone = false;
  p.on('error', () => { gone = true; }); p.on('exit', () => { gone = true; });
  const stop = () => { if (!gone) { try { process.kill(-p.pid); } catch { /* already gone */ } gone = true; } rmSync(home, { recursive: true, force: true }); };
  process.on('exit', stop);
  for (const s of ['SIGINT', 'SIGTERM']) process.on(s, () => process.exit(1));
  for (let i = 0; i < 100 && !gone; i++) { if (existsSync(`${process.env.XDG_RUNTIME_DIR}/${socket}`)) { await sleep(300); return socket; } await sleep(100); }
  stop();
  return null;
}

export class App {
  static async start() {
    if (!existsSync(appPath)) throw new Error(`no app at ${appPath}`);
    const a = new App();
    const screen = await hiddenScreen();
    note(screen ? 'window on a hidden screen (REVLAB_SHOW=1 shows it)' : 'window on the desktop');
    const port = 4600 + Math.floor(Math.random() * 1000);
    a.base = `http://127.0.0.1:${port}`;
    a.proc = spawn('WebKitWebDriver', [`--port=${port}`], { stdio: 'ignore', env: { ...process.env, TAURI_WEBVIEW_AUTOMATION: 'true', ...(screen ? { WAYLAND_DISPLAY: screen, DISPLAY: '', GDK_BACKEND: 'wayland' } : {}) } });
    a.proc.on('error', (e) => { console.log(`  FAIL  WebKitWebDriver did not start: ${e.message}`); process.exit(1); });
    for (let i = 0; ; i++) {
      try { await fetch(a.base + '/status'); break; } catch { if (i > 100) throw new Error('WebKitWebDriver does not answer'); await sleep(50); }
    }
    const s = await a.call('POST', '/session', { capabilities: { alwaysMatch: { 'webkitgtk:browserOptions': { binary: appPath, args: [] } } } });
    a.session = `/session/${s.sessionId}`;
    await a.call('POST', a.session + '/timeouts', { script: 900000 });
    for (let i = 0; ; i++) {
      if (await a.js('return typeof window.revlab === "object"')) break;
      if (i > 200) throw new Error('the page did not start');
      await sleep(50);
    }
    return a;
  }
  async call(method, path, body) {
    const r = await fetch(this.base + path, { method, body: body ? JSON.stringify(body) : undefined, headers: { 'content-type': 'application/json' } });
    const j = await r.json();
    if (!r.ok) throw new Error(`${path}: ${j.value?.error} ${j.value?.message}`);
    return j.value;
  }
  js(script, ...args) { return this.call('POST', this.session + '/execute/sync', { script, args }); }
  // Body of an async function; its return value comes back.
  async run(body, ...args) {
    const r = await this.call('POST', this.session + '/execute/async', {
      script: `const done = arguments[arguments.length - 1], args = [...arguments].slice(0, -1);
        (async () => { ${body} })().then((v) => done({ v: v ?? null }), (e) => done({ e: String(e) }));`, args });
    if (r.e) throw new Error(r.e);
    return r.v;
  }
  async find(css) { const e = await this.call('POST', this.session + '/element', { using: 'css selector', value: css }); return Object.values(e)[0]; }
  // Scrolled to first, as a user would.
  async click(css) { await this.js(`document.querySelector(arguments[0])?.scrollIntoView({ block: 'nearest' })`, css); return this.call('POST', `${this.session}/element/${await this.find(css)}/click`, {}).catch((e) => { throw new Error(`${css}: ${e.message}`); }); }
  // The form is drawn again after every entry, on a busy computer a moment late. A field replaced between finding it and typing is looked up again.
  async type(css, text) {
    for (let i = 0; ; i++) {
      try { const id = await this.find(css); await this.call('POST', `${this.session}/element/${id}/clear`, {}); return await this.call('POST', `${this.session}/element/${id}/value`, { text }); }
      catch (e) { if (i > 3 || !/stale element/.test(e.message)) throw e; await sleep(200); }
    }
  }
  // A real key press or release, through the window's own input path.
  async key(k, down) { return this.call('POST', this.session + '/actions', { actions: [{ type: 'key', id: 'keys', actions: [{ type: down ? 'keyDown' : 'keyUp', value: k }] }] }); }
  async text(css) { return this.call('GET', `${this.session}/element/${await this.find(css)}/text`); }
  async screenshot(file) {
    const { writeFileSync } = await import('node:fs');
    writeFileSync(file, Buffer.from(await this.call('GET', this.session + '/screenshot'), 'base64'));
  }
  async stop() { try { await this.call('DELETE', this.session); } catch { /* already gone */ } this.proc.kill(); await sleep(300); }
}
