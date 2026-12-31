import assert from "node:assert/strict";
import {readFileSync} from "node:fs";
import {pack, unpack, terminal} from "./compact.mjs";

function roundTrip(bytes) {
  const packed = pack(bytes);
  assert.deepEqual(pack(bytes), packed);
  assert.deepEqual(Buffer.from(unpack(Buffer.from(packed).toString("latin1"), bytes.length)), bytes);
}
let seed = 137;
const noisy = Buffer.from(Array.from({length:65536}, () => (seed = Math.imul(seed,1664525)+1013904223) >>> 24));
for (const n of [0,1,2,3,10,66,127,128,129,4096]) {
  roundTrip(noisy.subarray(0,n));
  roundTrip(Buffer.alloc(n,53));
}
roundTrip(Buffer.concat([noisy,noisy.subarray(0,512)]));
roundTrip(Buffer.from("ab".repeat(4096)));
for (const [data,length] of [[[0],1],[[0,1,0,2],1],[[0,1],2],[[128,0],3],[[192,0],3],
                             [[0,5,192,0,1],4],[[0,3,128,0],3],[[0,1],0]]) {
  assert.throws(() => unpack(String.fromCharCode(...data),length));
}
const wasm = readFileSync("build/web.wasm"), source = readFileSync("web/index.html","utf8");
assert.throws(() => terminal(source.replace("@WASM@", ""),wasm));
const page = terminal(source,wasm);
assert.equal(page.slice(0,8192),source.slice(0,8192));
assert.ok(!page.includes("@WASM@"));
const encoded = page.match(/var WASM = "([A-Za-z0-9+/=]+)";/)[1];
assert.deepEqual(Buffer.from(unpack(atob(encoded), wasm.length)),wasm);
const saved = source.length + wasm.toString("base64").length - 6 - page.length;
assert.ok(saved>=210000, saved);
console.log("Exact terminal WASM and malformed streams checked. Saved", saved, "bytes.");
