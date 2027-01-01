// node web/test_modem.mjs [build/site/holy-bible.html]
// Exercise our web audio callbacks without speakers, permission prompts or files of PCM.
import assert from "node:assert/strict";
import {readFileSync} from "node:fs";
import vm from "node:vm";
const bytes=new Uint8Array(readFileSync(process.argv[2] || "build/site/holy-bible.html"));
const source=readFileSync(new URL("modem.js",import.meta.url),"utf8");
const window=new EventTarget(), document=new EventTarget();
let audio=[], rate=48000, tracks=0, prompt;
const navigator={mediaDevices:{async getUserMedia(){
  await prompt;
  tracks++;
  const track={stop(){ tracks--; }};
  return {getTracks:()=>[track],getAudioTracks:()=>[track]};
}}};
class AudioContext {
  constructor() { this.sampleRate=rate; audio.push(this); }
  async resume() {}
  async close() { this.closed=true; }
  createMediaStreamSource() { return {connect(){}}; }
  createScriptProcessor(size,inputs,outputs) {
    assert.equal(size,4096); assert.equal(outputs,1);
    this.mic=!!inputs; return this;
  }
  connect() { this.ready=true; }
  disconnect() { this.ready=false; }
  process(samples) {
    const buffer={getChannelData:()=>samples};
    this.onaudioprocess({inputBuffer:buffer,outputBuffer:buffer});
  }
}
// Expose the wire encoder in this sandbox only, to forge an otherwise valid
// out-of-bounds header with a good CRC. The shipped API never exposes it.
vm.runInNewContext(source.replace("window.modem={","window.modem={encode,DATA,SAMPLES,"),{
  window,document,navigator,AudioContext,DOMException,Uint8Array
});
const {modem}=window, idle=()=>new Promise(resolve=>setImmediate(resolve));
const ignore=()=>{}, signal=()=>new AbortController().signal;
assert.equal(audio.length,0);
assert.throws(()=>modem.seconds(1000001));
rate=44100;
await assert.rejects(modem.receive(bytes.length,ignore,signal()),/48 kHz/);
rate=48000;
await assert.rejects(modem.receive(4294967295,ignore,signal()),/Invalid/);
await assert.rejects(modem.send(bytes,ignore,signal(),-1),/Invalid/);
const pending=new AbortController();
let allow;
prompt=new Promise(resolve=>{allow=resolve;});
let announcements=0;
const request=modem.receive(bytes.length,()=>announcements++,pending.signal);
await idle(); assert.equal(announcements,0,"Receiver announced before permission");
pending.abort(); allow(); await assert.rejects(request,{name:"AbortError"});
await idle(); assert.equal(tracks,0);
const hidden=modem.receive(bytes.length,ignore,signal());
await idle(); assert.equal(tracks,1);
document.hidden=true; document.dispatchEvent(new Event("visibilitychange"));
await assert.rejects(hidden,{name:"AbortError"}); assert.equal(tracks,0);
document.hidden=false;
const sample=new Float32Array(4096);
let read=0,missing=0;
const after=(have,total,next)=>{read=have;missing=next;};
const expected=await start(bytes.length);
async function start(length) {
  const result=modem.receive(length,after,signal());
  const mic=audio.at(-1);
  await idle();
  assert(mic.ready && mic.mic);
  return {result,mic};
}
function feed(mic,array) {
  for(let i=0;i<array.length;i+=4096) {
    sample.fill(0); sample.set(array.subarray(i,i+4096)); mic.process(sample);
  }
}
feed(expected.mic,modem.encode({length:4294967295,subarray:()=>new Uint8Array()},0));
feed(expected.mic,modem.encode(bytes,65535));
assert.equal(read,0);
const history=new Float32Array(512);
let random=42, p=0;
async function pass(sink,bytes,start=0,damage=false) {
  const sent=modem.send(bytes,ignore,signal(),start), speaker=audio.at(-1);
  await idle();
  assert(!speaker.mic && speaker.ready);
  let sampleNumber=0;
  while(speaker.ready) {
    speaker.process(sample);
    for(let i=0;i<sample.length;i++) {
      // Invert polarity, add background noise, introduce delay and two echoes.
      const n=sampleNumber++, frame=Math.floor(n/modem.SAMPLES)+start;
      let v=sample[i];
      if(damage && (frame===total-4 || frame===total-2 && n%modem.SAMPLES>14000)) v=0;
      random=(Math.imul(random,1664525)+1013904223)>>>0;
      history[p&511]=v;
      sample[i]=-0.4*history[(p-101)&511]+0.13*history[(p-116)&511]+
                0.06*history[(p-148)&511]+0.008*(random/4294967296-0.5);
      p++;
    }
    if(sink.ready) sink.process(sample);
  }
  await sent;
}
const total=Math.ceil(bytes.length/modem.DATA);
await pass(expected.mic,bytes,0,true);
assert.equal(read,total-2);
assert.equal(missing,total-4);
assert.equal(tracks,1);
await pass(expected.mic,bytes,missing);
assert.deepEqual(await expected.result,bytes);
assert.equal(tracks,0);
assert(audio.every(a=>a.closed));
console.log(bytes.length,"bytes,",total,"packets,",modem.seconds(bytes.length).toFixed(2),
            "seconds per pass. Full noisy loopback, dropped and damaged frames, replay, bounds, rate and mic cleanup passed.");
