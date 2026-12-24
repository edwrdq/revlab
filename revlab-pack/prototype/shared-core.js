  // Placeholder model: shaped to feel right, not physics. The real simulator replaces torque().
  disp(s) { return Math.PI / 4 * s.bore * s.bore * s.stroke * s.n / 1e6; }
  cyls(s) {
    const n = s.n, two = s.layout !== 'I', key = s.layout + n;
    const T = { I1: [1], I2: [1, 2], I3: [1, 3, 2], I4: [1, 3, 4, 2], I5: [1, 2, 4, 5, 3], I6: [1, 5, 3, 6, 2, 4], I8: [1, 6, 2, 5, 8, 3, 7, 4], V6: [1, 2, 3, 4, 5, 6], V8: [1, 8, 4, 3, 6, 5, 7, 2], F4: [1, 3, 2, 4], F6: [1, 6, 2, 4, 3, 5] };
    const inl = (m) => { if (T['I' + m]) return T['I' + m]; const a = []; for (let i = 1; i <= m; i += 2) a.push(i); for (let i = m - m % 2; i > 0; i -= 2) a.push(i); return a; };
    const alt = key === 'V6' || key === 'V8' || key === 'F4';
    const o = T[key] || (two ? inl(n / 2).flatMap((c) => [c, c + n / 2]) : inl(n));
    this.orderText = o.join('-');
    return Array.from({ length: n }, (_, i) => ({ num: i + 1, bank: !two ? 0 : alt ? i % 2 : (i < n / 2 ? 0 : 1), slot: !two ? i : alt ? i >> 1 : i % (n / 2), fire: o.indexOf(i + 1) * 720 / n }));
  }
  knock(s, r) { return s.ign + this.mapAt(s, r) + this.spool(s, r) * 7 + (s.cr - 11) * 2.2 + Math.max(0, s.afr - 13.2) * 3; }
  spool(s, r) { return s.boost / (1 + Math.exp(-(r - 3300) / 380)); }
  mapAt(s, r) { if (!s.map) return 0; const c = Math.max(0, Math.min(9, Math.round(r / 1000) - 1)); return s.map[0][c]; }
  torque(s, r) {
    const cam = s.cam / 100, p = (3900 + cam * 4600) * Math.sqrt(86 / s.stroke), x = (r - p) / p;
    let v = 1 - (x < 0 ? 0.35 + 0.5 * cam : 1.5) * x * x;
    const rt = 6000 * 650 / s.hdr, g = (r - rt) / 900;
    v *= 0.99 + 0.07 * Math.exp(-(g * g));
    const d = (s.ign + this.mapAt(s, r) - 2 + this.spool(s, r) * 3) / 20, a = (s.afr - 12.8) / 6;
    v *= (1 - 0.9 * d * d) * (1 - a * a) * (1 + (s.cr - 11) * 0.018);
    v *= 1 + this.spool(s, r) * 0.8;
    if (this.knock(s, r) > 6) v *= 0.93;
    return Math.max(0, 90 * this.disp(s) * v * 0.7376);
  }
  curve(s) { const o = []; for (let r = 1500; r <= s.lim; r += 100) { const t = this.torque(s, r); o.push([r, t, t * r / 5252]); } return o; }
  peak(c, k) { return c.reduce((a, b) => b[k] > a[k] ? b : a); }
  chart(s, base, w, h, pad, upto) {
    const now = this.curve(s), old = base ? this.curve(base) : null;
    const top = Math.max(...now.map((p) => Math.max(p[1], p[2])), ...(old || []).map((p) => Math.max(p[1], p[2]))) * 1.1;
    const st = top > 1200 ? 400 : top > 600 ? 200 : top > 300 ? 100 : top > 120 ? 50 : 20, max = Math.ceil(top / st) * st;
    const rmax = Math.max(s.lim, base ? base.lim : 0, 7000), X = (r) => pad + (r - 1000) / (rmax - 1000) * (w - pad - 12), Y = (v) => h - 28 - v / max * (h - 40);
    const path = (c, k) => c.map((p, i) => (i ? 'L' : 'M') + X(p[0]).toFixed(1) + ' ' + Y(p[k]).toFixed(1)).join('') || 'M0 0';
    const cut = upto ? now.filter((p) => p[0] <= upto) : now, ph = this.peak(now, 2), pt = this.peak(now, 1);
    const ys = [], xs = [];
    for (let v = 0; v <= max; v += st) ys.push({ v, y: Y(v), ty: Y(v) + 5 });
    for (let r = 2000; r <= rmax; r += rmax > 9500 ? 2000 : 1000) xs.push({ v: r / 1000 + 'k', x: X(r) });
    return { hp: path(cut, 2), tq: path(cut, 1), ohp: old ? path(old, 2) : 'M0 0', otq: old ? path(old, 1) : 'M0 0', ys, xs, X, Y, w, h, ph, pt, oph: old ? this.peak(old, 2) : null, opt: old ? this.peak(old, 1) : null };
  }
  name(s) { return s.n === 1 ? 'Single' : ({ I: 'Inline-', V: 'V', F: 'Flat-' })[s.layout] + s.n; }
  code(s) { return [s.layout + s.n, s.bore + 'x' + s.stroke, 'cr' + s.cr, 'cam' + s.cam, 'h' + s.hdr, 'i' + s.ign, 'f' + s.afr, 'b' + s.boost, 'r' + s.lim].join('_'); }
  setLayout(l) { this.setState((s) => ({ layout: l, n: l === 'I' ? s.n : Math.max(2, s.n + s.n % 2) })); }
  addCyl(d) { this.setState((s) => { const k = s.layout === 'I' ? 1 : 2; return { n: Math.max(k, Math.min(12, s.n + d * k)) }; }); }
  set(k) { return (e) => this.setState({ [k]: +e.target.value }); }

  sim = { rpm: 850, crank: 40, thr: 0, hold: false, mode: 'free', cut: 0, t: 0, flash: 0 };
  setCv = (el) => { this.cv = el; };
  press = (e) => { if (e.key && e.key !== ' ' && e.key !== 'Enter') return; if (e.key) e.preventDefault(); this.sim.hold = true; };
  release = () => { this.sim.hold = false; };
  pull = () => { this.sim.mode = 'pull'; this.sim.rpm = 1500; this.setState({ pulling: true, done: false }); };
  componentDidMount() {
    this.mq = matchMedia('(prefers-reduced-motion: reduce)');
    let last = performance.now(), ui = 0;
    const loop = (now) => {
      this.raf = requestAnimationFrame(loop);
      const dt = Math.min(0.05, (now - last) / 1000); last = now;
      this.step(dt); this.paint(); this.hum();
      if (now - ui > 90) { ui = now; const r = Math.round(this.sim.rpm / 10) * 10; if (r !== this.state.rpm) this.setState({ rpm: r }); }
    };
    this.raf = requestAnimationFrame(loop);
  }
  componentWillUnmount() { cancelAnimationFrame(this.raf); if (this.ac) this.ac.close(); }
  step(dt) {
    const m = this.sim, s = this.state; m.t += dt;
    if (m.mode === 'pull') {
      m.thr = 1; m.rpm += (s.lim - 1500) / 4.5 * dt;
      if (m.rpm >= s.lim) { m.mode = 'free'; m.thr = 0; this.setState({ pulling: false, done: true, pulls: (s.pulls || 0) + 1 }); if (this.onPulled) this.onPulled(); }
    } else {
      m.thr += ((m.hold ? 1 : 0) - m.thr) * Math.min(1, dt * 14);
      if (m.rpm >= s.lim) m.cut = 0.07;
      m.cut -= dt;
      const on = m.cut > 0 ? 0 : m.thr, still = this.mq.matches ? 0 : Math.sin(m.t * 5) * 14 + Math.sin(m.t * 12.7) * 9;
      m.rpm += (on * 9000 * (0.45 + 0.55 * m.rpm / 6000) - (1 - on) * (m.rpm - 850 - still) * 2.2) * dt;
    }
    const spin = this.mq.matches && m.mode === 'free' && !m.hold && m.rpm < 1000 ? 0 : m.rpm / 60 * 360 / 20;
    m.crank = (m.crank + spin * dt) % 720;
  }
  // Per-cylinder phase: 0-180 power, 180-360 exhaust, 360-540 intake, 540-720 compression.
  phase(c) { const a = (((this.sim.crank - c.fire) % 720) + 720) % 720, q = a * Math.PI / 180, l = 3.2; return { a, q, y: (Math.cos(q) + Math.sqrt(l * l - Math.sin(q) ** 2) - l + 1) / 2, k: Math.floor(a / 180) % 4 }; }
  paint() {
    const c = this.cv; if (!c || !c.clientWidth) return;
    const w = c.clientWidth, h = c.clientHeight, d = 2;
    if (c.width !== w * d || c.height !== h * d) { c.width = w * d; c.height = h * d; }
    const g = c.getContext('2d'); g.setTransform(d, 0, 0, d, 0, 0); g.clearRect(0, 0, w, h); g.lineJoin = 'round'; g.lineCap = 'round';
    this.draw(g, w, h, this.state);
  }
  // Placeholder sound: one looped 720-degree cycle with a pulse per cylinder in firing order, pitched by rpm.
  toggleSound = () => {
    if (this.state.sound) { this.setState({ sound: false }); if (this.vol) this.vol.gain.value = 0; return; }
    try {
      if (!this.ac) { this.ac = new (window.AudioContext || window.webkitAudioContext)(); this.vol = this.ac.createGain(); this.lp = this.ac.createBiquadFilter(); this.vol.gain.value = 0; this.lp.connect(this.vol); this.vol.connect(this.ac.destination); }
      this.ac.resume(); this.setState({ sound: true });
    } catch (e) { this.setState({ sound: false }); }
  };
  hum() {
    const s = this.state, m = this.sim; if (!s.sound || !this.ac) return;
    const key = s.layout + s.n + '|' + s.hdr;
    if (key !== this.bufKey) {
      this.bufKey = key; const sr = this.ac.sampleRate, N = Math.round(sr * 0.12), b = this.ac.createBuffer(1, N, sr), d = b.getChannelData(0), tau = 260 + s.hdr * 0.5;
      this.cyls(s).forEach((c, i) => { const at = Math.round(c.fire / 720 * N), amp = 0.75 + ((i * 37) % 11) / 22 + (c.bank ? 0.12 : 0); for (let k = 0; k < tau * 5; k++) d[(at + k) % N] += amp * Math.exp(-k / tau) * (Math.sin(k / tau * 2.6) + (Math.random() - 0.5) * 0.35); });
      let mean = 0, pk = 0; for (const v of d) mean += v / N; for (let i = 0; i < N; i++) { d[i] -= mean; pk = Math.max(pk, Math.abs(d[i])); } for (let i = 0; i < N; i++) d[i] /= pk;
      if (this.src) this.src.stop(); this.src = this.ac.createBufferSource(); this.src.buffer = b; this.src.loop = true; this.src.connect(this.lp); this.src.start();
    }
    const t = this.ac.currentTime;
    this.src.playbackRate.setTargetAtTime(m.rpm / 1000, t, 0.02);
    this.lp.frequency.setTargetAtTime(350 + m.rpm * 0.25 + m.thr * 1800, t, 0.03);
    this.vol.gain.setTargetAtTime(m.cut > 0 && m.rpm > 2000 ? 0.05 : 0.16 + m.thr * 0.22, t, 0.02);
  }
