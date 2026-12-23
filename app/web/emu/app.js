// SPDX-License-Identifier: GPL-3.0-only
// The page's microphone: a button, and which input. The sound goes to the engine in this page and nowhere else.
export function attach({ node, ac, status }) {
  const bar = document.createElement("div");
  bar.id = "mic-bar";
bar.className = "bar";
  const go = document.createElement("button"), pick = document.createElement("select"), note = document.createElement("span");
  go.type = "button";
  go.id = "mic";
  pick.id = "mic-pick";
  pick.setAttribute("aria-label", "Which microphone");
  pick.hidden = true;
  pick.style.cssText = "font:inherit;color:var(--ink);background:var(--card);border:1px solid var(--muted);border-radius:8px;padding:.3em .5em;min-height:2.2em;max-width:22em";
  bar.append(go, pick, note);
  document.getElementById("status").parentElement.before(bar);
  let live = null, busy = false;

  function show() {
    go.textContent = live ? "Stop microphone" : "Use microphone";
    go.setAttribute("aria-pressed", live ? "true" : "false");
    note.textContent = live ? "Listening. Clap, or hum one note." : "Wear headphones, or the speakers feed back into it.";
  }
  function stop() {
    if (!live) return;
    live.mic.port.postMessage("off");
    live.src.disconnect();
    live.mic.disconnect();
    live.stream.getTracks().forEach((t) => { t.onended = null; t.stop(); });
    live = null;
    show();
  }
  async function start(id) {
    if (busy) return;
    busy = true;
    stop();
    status("");
    try {
      // the raw microphone: a browser's voice clean-up would remove the room
      const audio = { echoCancellation: false, noiseSuppression: false, autoGainControl: false };
      if (id) audio.deviceId = { exact: id };
      const stream = await navigator.mediaDevices.getUserMedia({ audio });
      try {
        const src = ac.createMediaStreamSource(stream);
        const mic = new AudioWorkletNode(ac, "aureole-mic", { numberOfInputs: 1, numberOfOutputs: 1 });
        src.connect(mic).connect(ac.destination);          // (its output is silence: connected so that it runs)
        live = { stream, src, mic };
      } catch (e) { stream.getTracks().forEach((t) => t.stop()); throw e; }
      const track = stream.getAudioTracks()[0];
      track.onended = () => { stop(); status("The microphone was unplugged."); };
      const now = track.getSettings().deviceId;
      const all = (await navigator.mediaDevices.enumerateDevices()).filter((d) => d.kind === "audioinput");
      pick.replaceChildren(...all.map((d, i) => new Option(d.label || `Microphone ${i + 1}`, d.deviceId, false, d.deviceId === now)));
      pick.hidden = all.length < 2;
    } catch (e) {
      status(e.name === "NotAllowedError" ? "The browser did not allow the microphone: allow it for this page, then try again."
        : e.name === "NotFoundError" ? "No microphone found." : `The microphone did not start: ${e.message || e}`);
    }
    busy = false;
    show();
  }
  go.addEventListener("click", () => (live ? stop() : start(pick.value)));
  pick.addEventListener("change", () => start(pick.value));
  show();
}
