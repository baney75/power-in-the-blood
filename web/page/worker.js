/* The slow work, away from the screen: reading pictures, repairing, opening. */
"use strict";
let app, tried = 0;
// Does this browser have the fast instructions? This tiny program only passes if it does.
const FAST = WebAssembly.validate(new Uint8Array([0, 97, 115, 109, 1, 0, 0, 0, 1, 5, 1, 96, 0, 1, 123, 3, 2, 1, 0, 10, 10, 1, 8, 0, 65, 0, 253, 15, 253, 98, 11]));
const put = bytes => { const at = app.take(bytes.length); if (!at) throw Error("memory"); new Uint8Array(app.memory.buffer).set(bytes, at); return at; };
const copy = (at, n) => new Uint8Array(app.memory.buffer).slice(at, at + n);
function mend(have) {
  tried = have;
  const n = app.mend();
  if (n) postMessage({ kind: "file", file: copy(app.file(), n) });
  return n;
}
const jobs = {
  /* parts: where the programs are, or the programs themselves when everything is in one file */
  async start({ fast, plain, pack }) {
    if (pack) {
      // WebKit can reject Blob reads in a worker when reopening the saved file offline.
      const all = await new Response(new Response(pack).body.pipeThrough(new DecompressionStream("gzip"))).arrayBuffer();
      fast = plain = new Uint8Array(all, 4 + new DataView(all).getUint32(0));
    }
    let code = FAST ? fast : plain;
    if (typeof code === "string") code = await (await fetch(code)).arrayBuffer();
    app = (await WebAssembly.instantiate(code, { env: { tell: (done, all) => postMessage({ kind: "opening", part: done / all }) } })).instance.exports;
    app._initialize();
  },
  see({ pixels, width, height }) {
    const at = put(new Uint8Array(pixels.buffer)), where = app.see(at, width, height); // looking can move the memory, so find it after
    const r = Array.from(new Float32Array(app.memory.buffer, where, 7));
    app.give(at);
    const across = app.across(), down = app.down();
    postMessage({ kind: "saw", tiles: r[0], marks: r[1], cell: r[2], clear: r[3], sheet: r[4], sheets: r[5], have: r[6], across, down, map: r[0] ? copy(app.tiles(), across * down) : null });
    if (r[6] > 1.03 && r[6] > tried * 1.1) mend(r[6]);
  },
  /* No more pictures are coming: try with what there is. */
  last({ have }) { if (have > .9 && have > tried) mend(have); },
  open({ file }) {
    const at = put(file), text = app.words(at, file.length);
    if (!text) return postMessage({ kind: "strange", newer: file[0] === 80 && file[1] === 87 && file[2] > 1 });
    postMessage({ kind: "words", text: new TextDecoder().decode(copy(text, app.words_size())) });
  },
  draw({ file, sheets, big }) {
    const at = put(file), pages = [], width = big ? 1143 : 2358, height = big ? 1467 : 3006, size = (width + 7 >> 3) * height;
    for (let i = 0; i < sheets; i++) { const p = app.draw(at, file.length, i, sheets, big ? 1 : 0); pages.push({ width, height, bits: copy(p, size) }); app.give(p); }
    app.give(at);
    postMessage({ kind: "pages", pages });
  },
};
let line = Promise.resolve();
onmessage = e => {
  line = line.then(() => jobs[e.data.kind](e.data)).catch(x => { console.log(x); postMessage({ kind: "trouble", why: String(x) }); })
    .then(() => postMessage({ kind: "idle", was: e.data.kind }));
};
