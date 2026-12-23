// SPDX-License-Identifier: GPL-3.0-only
// The microphone's half of the audio thread: a node of its own hands each quantum straight to the app (app/web.c).
globalThis.fm1App = { load(fm1) { globalThis.fm1App.ex = fm1.ex; globalThis.fm1App.mem = fm1.mem; } };

class AureoleMic extends AudioWorkletProcessor {
  constructor() {
    super();
    this.live = true;
    globalThis.fm1App.ex.web_mic(1);
    this.port.onmessage = () => { if (this.live) { this.live = false; globalThis.fm1App.ex.web_mic(0); } };   // off
  }
  process(inputs) {
    if (!this.live) return false;
    const { ex, mem } = globalThis.fm1App, inp = inputs[0], n = inp.length ? inp[0].length : 128;
    const l = new Float32Array(mem.buffer, ex.web_mic_l(), n), r = new Float32Array(mem.buffer, ex.web_mic_r(), n);
    if (inp.length) { l.set(inp[0]); r.set(inp[1] || inp[0]); } else { l.fill(0); r.fill(0); }
    ex.web_mic_push(n);
    return true;
  }
}
registerProcessor("aureole-mic", AureoleMic);
