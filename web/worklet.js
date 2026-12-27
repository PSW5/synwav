// SPDX-License-Identifier: GPL-3.0-only
// load engine.js before this file
class SynwavAir extends AudioWorkletProcessor {
  constructor() {
    super();
    this.t = 0; this.busy = 0; this.n = 0; this.q = [];
    this.port.onmessage = async (e) => {
      const m = e.data;
      if (m.type === "load") {
        const a = new Fm1Air(); this.a = null; this.q = [];
        try { await a.load(m.wasm, m.units, () => currentTime * 1000, m.fw, m.snap); } catch (x) { this.port.postMessage({ type: "fail", why: String(x) }); return; }
        this.a = a;
        this.q.forEach((q) => a.input(q)); this.q = [];
        this.port.postMessage({ type: "ready" });
      } else if (this.a) this.a.input(m);
      else this.q.push(m);
    };
  }
  process(i, o) {
    if (!this.a) return true;
    const L = o[0][0], R = o[0][1] || new Float32Array(L.length);
    this.a.render(L, R, L.length);
    if (currentTime - this.t >= 1 / 30) {
      this.t = currentTime;
      const s = this.a.state();
      s.type = "frame";
      this.port.postMessage(s, s.u.filter((u) => u.fb).map((u) => u.fb.buffer));
    }
    return true;
  }
}
registerProcessor("synwav", SynwavAir);
