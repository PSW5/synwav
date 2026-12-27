// SPDX-License-Identifier: GPL-3.0-only
// Several FM-1s (app.wasm, built from the sources the installed firmware is built from) on one air: each hands the others
// the Wi-Fi frames it sends. The page and its AudioWorklet share this file.
class Fm1Air {
  constructor() { this.u = []; this.loss = 0; this.frames = 0; this.lost = 0; this.air = [0, 0, 0]; this.drop = [0, 0, 0]; this.ev = []; this.loop = 0; this.off = 0; this.now = 0; this.seed = 1; }
  rnd() { this.seed = (this.seed * 1103515245 + 12345) >>> 0; return (this.seed >>> 8) / 16777216; }
  // snap: go on from another Fm1Air (the page moves the units to the audio thread without a restart)
  async load(bytes, n, clock, fw = "synwav", snap = null) {
    this.fw = FM1_FW[fw];
    const t0 = snap ? snap.clock - clock() : 0; this.clock = () => clock() + t0;
    const mod = await WebAssembly.compile(bytes);
    for (let i = 0; i < n; i++) {
      const x = { on: true, blits: -1, btn: 0, keys: 0, db: 0, dk: 0 };
      const wasi = {
        clock_time_get: (id, prec, out) => { new DataView(x.ex.memory.buffer).setBigUint64(out, BigInt(Math.max(0, Math.round(this.clock() * 1e6))), true); return 0; },
        fd_write: (fd, iov, k, out) => { new DataView(x.ex.memory.buffer).setUint32(out, 0, true); return 0; },
        proc_exit: () => {},
      };
      const stub = (o) => new Proxy(o, { get: (t, k) => (k in t ? t[k] : () => 0) });
      const inst = await WebAssembly.instantiate(mod, { wasi_snapshot_preview1: stub(wasi), env: stub({}) });
      x.ex = inst.exports;
      if (snap) {
        const { mem, ...rest } = snap.u[i], m = x.ex.memory, more = mem.byteLength - m.buffer.byteLength;
        if (more > 0) m.grow(more / 65536);
        new Uint8Array(m.buffer).set(new Uint8Array(mem)); Object.assign(x, rest, { blits: -1 }); this.u.push(x); continue;
      }
      if (x.ex._initialize) x.ex._initialize();
      x.ex.web_unit(i + 1);
      x.ex.web_master(2800);
      x.ex.web_boot();
      this.u.push(x);
    }
    if (snap) Object.assign(this, snap.a);
  }
  snap() {
    const { loss, frames, lost, air, drop, ev, loop, hold, now, next, seed } = this;
    return { clock: this.clock(), a: { loss, frames, lost, air, drop, ev, loop, hold, now, next, seed }, u: this.u.map(({ ex, ...r }) => ({ ...r, mem: ex.memory.buffer.slice(0) })) };
  }
  // what one sends goes to every other on its channel; loss: the share that is dropped at random
  exchange() {
    this.u.forEach((a, i) => {
      let n;
      while ((n = a.ex.web_air_out_len())) {
        const ch = a.ex.web_air_out_ch(), f = new Uint8Array(a.ex.memory.buffer, a.ex.web_air_out(), n).slice();
        a.ex.web_air_out_pop();
        if (!a.on) continue;
        this.frames++; this.air[i]++;
        for (const b of this.u) {
          if (b === a || !b.on) continue;
          if (this.rnd() < this.loss) { this.lost++; this.drop[i]++; continue; }
          new Uint8Array(b.ex.memory.buffer, b.ex.web_air_in_buf(), n).set(f);
          b.ex.web_air_in(n, ch);
        }
      }
    });
  }
  // n samples (44.1 kHz) into L and R; the air is served every 32
  render(L, R, n) {
    for (let at = 0; at < n; at += 32) {
      const k = Math.min(32, n - at);
      this.now += k / 44.1;
      if (this.ev.length) this.script();
      if (this.loop && this.fw.play && this.now >= this.next) { this.next = this.now + 40; this.u.forEach((x, i) => { if (x.on && !x.hand) this.fw.play(this, x, i); }); }
      for (const x of this.u) {
        if (!x.on) continue;
        x.ex.web_render(k);
        const l = new Float32Array(x.ex.memory.buffer, x.ex.web_out_l(), k), r = new Float32Array(x.ex.memory.buffer, x.ex.web_out_r(), k);
        if (L) for (let j = 0; j < k; j++) { L[at + j] += l[j] * 0.8; R[at + j] += r[j] * 0.8; }
      }
      this.exchange();
    }
  }
  input(m) {
    const x = this.u[m.unit || 0];
    if (m.type === "loss") this.loss = m.value;
    else if (m.type === "power") x.on = m.on;
    else if (m.type === "buttons") { x.btn = m.mask >>> 0; x.ex.web_buttons((x.btn | x.db) >>> 0); }
    else if (m.type === "keys") { x.keys = m.mask >>> 0; x.ex.web_keys((x.keys | x.dk) >>> 0); }
    else if (m.type === "setup") this.queue(this.fw.setup());
    else if (m.type === "demo") { this.hold = !!m.hold; this.demo(m.on); }      // hold: PLAY is not pressed before a "go"
    else if (m.type === "go") this.u.forEach((x, i) => { if (x.ex.web_st(1) === 0 && !x.ex.web_st(8)) this.queue([[0, i, "b", FM1_B.PLAY, 80]]); });
    else if (m.type === "try") x.ex.web_try(m.kind, m.mv, m.hide);
    else if (m.type === "hand") { x.hand = m.on; this.ev = this.ev.filter((e) => e[1] !== (m.unit || 0)); x.db = x.dk = 0; x.ex.web_buttons(x.btn); x.ex.web_keys(x.keys); }
    else if (m.type === "enc") x.ex.web_enc(m.role, m.n | 0);
    else if (m.type === "master") x.ex.web_master(m.value | 0);
  }
  // the demo: [ms, unit, "b" button or "k" key, which, held for ms], by the units' own time
  queue(list) {
    for (const [at, u, k, v, hold] of list) this.ev.push([this.now + at, u, k, v, 1], [this.now + at + hold, u, k, v, 0]);
    this.ev.sort((a, b) => a[0] - b[0]);
  }
  script() {
    while (this.ev.length && this.ev[0][0] <= this.now) {
      const [, u, k, v, d] = this.ev.shift(), x = this.u[u], f = k === "b" ? "db" : "dk";
      x[f] = d ? x[f] | 1 << v : x[f] & ~(1 << v);
      if (k === "b") x.ex.web_buttons((x.btn | x.db) >>> 0); else x.ex.web_keys((x.keys | x.dk) >>> 0);
    }
    if (!this.ev.length && this.loop && this.fw.phrase) this.queue(this.fw.phrase(500));
  }
  demo(on) {
    this.loop = on; this.next = 0;
    if (!on) { this.ev = []; for (const x of this.u) { x.db = x.dk = 0; x.ex.web_buttons(x.btn); x.ex.web_keys(x.keys); } }
    this.fw.demo(this, on);
  }
  state() {
    return {
      now: this.now, demo: !!this.loop, drop: this.drop.slice(),
      frames: this.frames, lost: this.lost, air: this.air.slice(),
      u: this.u.map((x) => {
        const e = x.ex, b = e.web_blits(), s = {
          on: x.on, hb: (x.btn | x.db) >>> 0, hk: (x.keys | x.dk) >>> 0, lit: e.web_lit_buttons() >>> 0, keys: e.web_lit_keys() >>> 0, radio: e.web_radio() | 0, ...this.fw.read(e),
        };
        if (b !== x.blits) { x.blits = b; s.fb = new Uint16Array(e.memory.buffer, e.web_fb(), 57600).slice(); }
        return s;
      }),
    };
  }
}
const FM1_B = { FX: 0, SEL: 1, ENV: 2, LFO: 3, EDIT: 4, GLO: 5, HOME: 6, SAVE: 7, ARP: 8, SEQ: 9, PLAY: 10, REC: 11, OCTDN: 12, OCTUP: 13 };
// what belongs to the firmware: its set-up, its demo player, and what the page reads
const FM1_FW = {
  // B takes SHELL; in the demo the two units really play
  synwav: {
    setup: () => [[700, 1, "b", FM1_B.OCTUP, 60], [1100, 1, "b", FM1_B.OCTUP, 60]],
    demo() {},
    read: (e) => ({ st: Array.from({ length: 24 }, (_, i) => e.web_st(i)) }),
    // the firmware says which column and for how long; it is played with a little error
    play(a, x, i) {
      const s = (n) => x.ex.web_st(n), p = s(1), r = a.rnd(), b = FM1_B, tap = (k, v, ms) => a.queue([[0, i, k, v, ms]]);
      if (a.now < 4500 || a.now < (x.wait || 0)) return;
      if (p !== 0) x.lobby = 0; else x.lobby ||= a.now;      // the start screen stays for a while after a match too
      if (p === 0 && (a.hold || a.now < x.lobby + 4500)) return;
      if (p === 0) { if (!s(8)) tap("b", b.PLAY, 80); x.wait = a.now + 1500 + 900 * r; return; }
      if (p !== 2) { x.wait = a.now + 300; return; }
      const store = s(9), alive = s(4);
      if (alive < 4 && store >= 4 && r < .3) { tap("b", b.OCTDN, 80); x.wait = a.now + 300; return; }
      if (store >= 6 && r < .08) { tap("b", b.OCTUP, 80); x.wait = a.now + 300; return; }
      const key = s(11), ms = s(12);
      if (key > 26 || r < .3) {          // nothing to guard against, or time to attack: hold a key in line with a form still there
        const three = s(19) > 2 && s(15) && s(20), up = (m, f) => [0, 1, 2, 3, 4, 5].filter((n) => m >> n & 1 && f(n));
        const c = three ? [...up(s(15), (n) => n > 2), ...up(s(20), (n) => n < 3)] : up(s(15) || s(20), () => true), at = c[a.rnd() * c.length | 0];
        if (at === undefined) { x.wait = a.now + 300; return; }
        tap("k", Math.max(0, Math.min(26, ((198 - 36 * at) / 8 | 0) + (a.rnd() * 3 | 0) - 1)), 1900); x.wait = a.now + 450 + 900 * a.rnd(); return;
      }
      if (x.dk >> key & 1) return;
      tap("k", key, Math.max(60, ms + (a.rnd() - .5) * 260)); x.wait = a.now + 220 + 520 * a.rnd();
    },
  },
};
globalThis.Fm1Air = Fm1Air;
if (typeof module !== "undefined") module.exports = { Fm1Air, FM1_FW, FM1_B };
