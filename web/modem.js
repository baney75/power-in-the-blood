// Short OFDM packets. Use nearby devices at moderate volume, never headphones.
// Each symbol carries 8 bytes across 64 tones (1125 to 12938 Hz). Changes in
// phase carry the data, so constant delays and speaker polarity cancel out.
(() => {
  "use strict";
  const RATE = 48000, N = 256, STEP = N + 80, SYMS = 48, SYNC = 512;
  const SIZE = 8 * SYMS, DATA = SIZE - 12, SAMPLES = SYNC + (SYMS + 1) * STEP + 128;
  function count(length) {
    if (!Number.isSafeInteger(length) || length < 1 || length > 1000000) throw Error("Invalid edition size");
    return Math.ceil(length / DATA);
  }
  const wave = (length, f) => Float32Array.from({length}, (_, i) => f(i));
  const cos = wave(N, i => Math.cos(i * 2 * Math.PI / N)), sin = wave(N, i => cos[(i+192)%N]);
  const chirp = wave(SYNC, i => Math.sin(2*Math.PI*i*(1200+4300*i/SYNC)/RATE));
  // Extended Hamming code. Spread each nibble's eight bits across the band.
  const code = Array.from({length:16}, (_, i) =>
    (i&1 ? 170 : 0) ^ (i&2 ? 204 : 0) ^ (i&4 ? 240 : 0) ^ (i&8 ? 255 : 0));
  function crc(bytes) {
    let x = -1;
    for (let i = 0; i < SIZE-4; i++) {
      x ^= bytes[i];
      for (let j = 0; j < 8; j++) x = (x >>> 1) ^ (x&1 ? 0xedb88320 : 0);
    }
    return ~x >>> 0;
  }
  function fft(x,y,dir) {
    for (let i=1,j=0; i<N; i++) {
      let bit=N/2;
      while (j&bit) { j ^= bit; bit >>= 1; }
      j |= bit;
      if (j>i) { let t=x[j]; x[j]=x[i]; x[i]=t; t=y[j]; y[j]=y[i]; y[i]=t; }
    }
    for (let h=1; h<N; h*=2) for (let i=0; i<N; i+=2*h) for (let j=i; j<i+h; j++) {
      const k=(j-i)*N/(2*h), c=cos[k], s=dir*sin[k];
      const a=c*x[j+h]-s*y[j+h], b=c*y[j+h]+s*x[j+h];
      x[j+h]=x[j]-a; y[j+h]=y[j]-b; x[j]+=a; y[j]+=b;
    }
  }
  function encode(bytes,index) {
    const frame=new Uint8Array(SIZE), header=new DataView(frame.buffer);
    header.setUint16(0,0x4201); header.setUint32(2,bytes.length); header.setUint16(6,index);
    frame.set(bytes.subarray(index*DATA,(index+1)*DATA),8);
    header.setUint32(SIZE-4,crc(frame));
    const pcm=new Float32Array(SAMPLES), x=new Float32Array(N), y=new Float32Array(N);
    const phase=Uint8Array.from({length:64},(_,j) => (j*j*2 + 11*j) & 255);
    for(let i=0;i<SYNC;i++) pcm[i]=chirp[i]*0.24;
    for(let s=0; s<=SYMS; s++) {
      x.fill(0); y.fill(0);
      for(let j=0; j<64; j++) {
        if(s) {
          const byte=frame[(s-1)*8+(j&7)], mask=1<<(j>>3);
          phase[j]+=(code[byte&15]&mask ? 32 : 96)*(code[byte>>4]&mask ? 1 : -1);
        }
        x[6+j]=cos[phase[j]]; y[6+j]=sin[phase[j]];
      }
      fft(x,y,1);
      // Cyclic prefix for echoes, short ramp to soften symbol boundaries.
      for(let i=0; i<STEP; i++) pcm[SYNC+s*STEP+i]=x[(i-STEP)&255]*0.032*Math.min(1,i/12);
    }
    return pcm;
  }
  function decode(pcm,at) {
    const frame=new Uint8Array(SIZE), x=new Float32Array(N), y=new Float32Array(N);
    const prevX=new Float32Array(64), prevY=new Float32Array(64), scores=new Float32Array(256);
    for(let s=0; s<=SYMS; s++) {
      const offset=at+SYNC+(s+1)*STEP-N-14;
      x.set(pcm.subarray(offset,offset+N)); y.fill(0); fft(x,y,-1);
      scores.fill(0);
      let power=0;
      for(let j=6;j<70;j++) power+=x[j]*x[j]+y[j]*y[j];
      for(let j=0;j<64;j++) {
        const a=x[6+j], b=y[6+j], u=prevX[j], v=prevY[j];
        prevX[j]=a; prevY[j]=b;
        // Weight fades and dropouts less than clear tones.
        const w=1/(a*a+b*b+u*u+v*v+power/256+1e-12);
        const re=(a*u+b*v)*w, im=(b*u-a*v)*w, mask=1<<(j>>3), base=(j&7)*32;
        for(let k=0;k<16;k++) {
          const sign=code[k]&mask ? 1 : -1;
          scores[base+k]+=re*sign; scores[base+16+k]+=im*sign;
        }
      }
      if(s) for(let j=0;j<16;j++) {
        let best=0;
        for(let k=1;k<16;k++) if(scores[16*j+k]>scores[16*j+best]) best=k;
        frame[(s-1)*8+(j>>1)] |= best<<((j&1)*4);
      }
    }
    return frame;
  }
  function receiver(length, progress, finish) {
    // No allocation or loop bounds from the wire. One trusted edition and
    // one packet of PCM plus one audio callback are all we ever retain.
    const total=count(length), bytes=new Uint8Array(length), seen=new Uint8Array(total);
    const pcm=new Float32Array(SAMPLES+4096);
    let have=0, next=0, used=0, locked=false;
    return {
      ready: () => progress(0,total,0),
      input: chunk => {
      pcm.set(chunk,used); used+=chunk.length;
      let at=0;
      while(at+SYNC<=used) {
        if(!locked) {
          let dot=0, energy=0;
          for(let i=0;i<SYNC;i++) { const v=pcm[at+i]; dot+=v*chirp[i]; energy+=v*v; }
          if(dot*dot<=energy*24) { at++; continue; }
          locked=true;
        }
        if(at+SAMPLES-100>used) break;
        const frame=decode(pcm,at), h=new DataView(frame.buffer), index=h.getUint16(6);
        at+=SAMPLES-100; locked=false;
        if(h.getUint16(0)!==0x4201 || h.getUint32(2)!==length || index>=total || seen[index] ||
           h.getUint32(SIZE-4)!==crc(frame)) continue;
        const dest=index*DATA;
        bytes.set(frame.subarray(8,8+Math.min(DATA,length-dest)),dest);
        seen[index]=1; have++;
        while(seen[next]) next++;
        progress(have,total,next);
        if(have===total) return finish(bytes); // Caller must verify the complete edition digest.
      }
      pcm.copyWithin(0,at,used); used-=at;
    }
    };
  }
  // Start only from an explicit gesture. Stop on navigation, lock or tab switch,
  // including when a permission prompt resolves after cancellation.
  function run(signal,start) {
    return new Promise((resolve,reject) => {
      let context, stream, node, done=false;
      function finish(result,error) {
        if(done) return;
        done=true;
        signal.removeEventListener("abort",stop);
        document.removeEventListener("visibilitychange",hide);
        window.removeEventListener("pagehide",stop);
        if(node) { node.onaudioprocess=null; node.disconnect(); }
        if(stream) stream.getTracks().forEach(track=>track.stop());
        if(context) context.close().catch(()=>{});
        if(error) reject(error); else resolve(result);
      }
      const stop=()=>finish(null,new DOMException("Stopped","AbortError"));
      const hide=()=>{ if(document.hidden) stop(); };
      if(signal.aborted || document.hidden) return stop();
      signal.addEventListener("abort",stop);
      document.addEventListener("visibilitychange",hide);
      window.addEventListener("pagehide",stop);
      async function open() {
        context=new AudioContext({sampleRate:RATE});
        if(context.sampleRate!==RATE) throw Error("48 kHz audio required");
        await context.resume();
        if(done) return;
        const process=start(finish);
        if(done) return;
        if(process.input) {
          stream=await navigator.mediaDevices.getUserMedia({audio:{
            echoCancellation:false,noiseSuppression:false,autoGainControl:false,sampleRate:RATE
          }});
          if(done) return stream.getTracks().forEach(track=>track.stop());
          stream.getAudioTracks()[0].onended=stop;
        }
        // Fixed-size callbacks keep long transfers independent of recording length.
        node=context.createScriptProcessor(4096,stream?1:0,1);
        node.onaudioprocess=e=>{
          try { process.input ? process.input(e.inputBuffer.getChannelData(0)) : process.output(e.outputBuffer.getChannelData(0)); }
          catch(error) { finish(null,error); }
        };
        if(stream) context.createMediaStreamSource(stream).connect(node);
        node.connect(context.destination);
        if(process.ready) process.ready();
      }
      open().catch(error=>finish(null,error));
    });
  }
  window.modem={
    seconds:length=>count(length)*SAMPLES/RATE,
    receive:(length,progress,signal)=>run(signal,finish=>receiver(length,progress,finish)),
    send:(bytes,progress,signal,startPacket=0)=>run(signal,finish=>{
      const total=count(bytes.length);
      if(!(bytes instanceof Uint8Array) || !Number.isInteger(startPacket) || startPacket<0 || startPacket>=total)
        throw Error("Invalid packet");
      let index=startPacket, pcm, offset=0, drain=0;
      progress(index,total,index);
      return {output:block=>{
        block.fill(0);
        if(index===total) { if(++drain===5) finish(); return; }
        for(let i=0;i<block.length && index<total;) {
          if(!pcm) pcm=encode(bytes,index);
          const n=Math.min(block.length-i,pcm.length-offset);
          block.set(pcm.subarray(offset,offset+n),i); offset+=n; i+=n;
          if(offset===pcm.length) { offset=0; pcm=null; index++; progress(index,total,index); }
        }
      }};
    })
  };
})();
