// Keep read.html self-contained, including on browsers without streaming codecs.
import {readFileSync, writeFileSync} from "node:fs";
import {pathToFileURL} from "node:url";

export function pack(bytes) {
  const n = bytes.length;
  if (n > 16777216) throw Error("Terminal too large");
  // Cheapest path to each byte boundary. Remember the winning run's start and distance.
  const cost = new Int32Array(n+1).fill(2*n+1), from = new Int32Array(n+1);
  const distance = new Int32Array(n+1);
  const head = new Int32Array(1<<20).fill(-1), prev = new Int32Array(n);
  cost[0] = 0;
  for (let i=0; i<n; i++) {
    function offer(length, size, d) {
      const end = i+length;
      if (cost[i]+size < cost[end]) {
        cost[end] = cost[i]+size;
        from[end] = i;
        distance[end] = d;
      }
    }
    for (let j=1; j<=Math.min(128,n-i); j++) offer(j,j+1,0);
    if (i+3>n) continue;
    // Visit recent matches first. A farther copy never costs less for the same length.
    const hash = ((bytes[i]*257+bytes[i+1])*257+bytes[i+2]) & (head.length-1);
    prev[i] = head[hash];
    head[hash] = i;
    let best = 2, searched = 0;
    for (let p=prev[i]; p>=0 && i-p<=65536 && searched++<96 && best<66; p=prev[p]) {
      let k = 0;
      while (k<66 && i+k<n && bytes[p+k]===bytes[i+k]) k++;
      for (let j=best+1; j<=k; j++) offer(j,i-p<=2048 && j<=10 ? 2 : 3,i-p);
      best = Math.max(best,k);
    }
  }
  const out = new Uint8Array(cost[n]);
  for (let i=n; i>0; i=from[i]) {
    let pos = cost[from[i]];
    const d = distance[i]-1, length = i-from[i];
    if (d<0) {
      out[pos++] = length-1;
      out.set(bytes.subarray(from[i],i),pos);
    } else if (d<2048 && length<=10) {
      out[pos++] = 128+8*(length-3)+(d>>8);
      out[pos] = d;
    } else {
      out[pos++] = 192+length-3;
      out[pos++] = d>>8;
      out[pos] = d;
    }
  }
  return out;
}

// Inlined in the terminal. 0xxxxxxx literal, 10lllDDD short copy, 11llllll long copy.
export function unpack(raw, size) {
  if (!Number.isSafeInteger(size) || size<0 || size>16777216) throw Error();
  var out = new Uint8Array(size), i = 0, pos = 0;
  while (i<raw.length) {
    var tag = raw.charCodeAt(i++), n = tag+1;
    if (tag<128) {
      if (i+n>raw.length || pos+n>size) throw Error();
      while (n--) out[pos++] = raw.charCodeAt(i++);
    } else {
      var short = tag<192;
      if (i+(short ? 1 : 2)>raw.length) throw Error();
      n = 3+(short ? (tag>>3)&7 : tag&63);
      var high = short ? tag&7 : raw.charCodeAt(i++);
      var d = 1+high*256+raw.charCodeAt(i++);
      if (d>pos || pos+n>size) throw Error();
      while (n--) {
        out[pos] = out[pos-d];
        pos++;
      }
    }
  }
  if (pos!==size) throw Error();
  return out;
}

export function terminal(source, bytes) {
  const data = Buffer.from(pack(bytes));
  if (!bytes.equals(unpack(data.toString("latin1"),bytes.length))) throw Error("Bad terminal stream");
  for (const [hook,value] of [["@WASM@",data.toString("base64")],
                             ["/* unpack */null",unpack.toString()],["/* size */0",bytes.length]]) {
    if (source.split(hook).length!==2) throw Error("Expected one "+hook);
    source = source.replace(hook,()=>value);
  }
  return source;
}

if (import.meta.url===pathToFileURL(process.argv[1]).href) {
  writeFileSync("build/site/read.html", terminal(readFileSync("web/index.html","utf8"),readFileSync("build/web.wasm")));
}
