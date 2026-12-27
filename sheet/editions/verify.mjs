import {createHash} from "node:crypto";
import {readFileSync as read} from "node:fs";
const {instance} = await WebAssembly.instantiate(read("build/paper/engine.wasm"), {env:{tell(){}}});
const app = instance.exports, data = read(process.argv[2]);
app._initialize();
const at = app.take(data.length);
new Uint8Array(app.memory.buffer).set(data, at);
const text = app.words(at, data.length);
if (!text) throw Error("Unreadable edition");
const plain = Buffer.from(app.memory.buffer, text, app.words_size());
if (process.argv[3] === "--digest" ?
    createHash("sha256").update(plain).digest("hex") !== process.argv[4] : !read(process.argv[3]).equals(plain))
  throw Error("Verse text or numbering changed during compression");
