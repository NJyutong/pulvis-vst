// An original, deterministic four-second source for the live and file paths.
import {writeFileSync} from 'node:fs';
const sr=48000, frames=sr*4;
const wav=Buffer.alloc(44+frames*4);
wav.write('RIFF');
wav.writeUInt32LE(wav.length-8,4);
wav.write('WAVEfmt ',8);
wav.writeUInt32LE(16,16);
wav.writeUInt16LE(1,20);
wav.writeUInt16LE(2,22);
wav.writeUInt32LE(sr,24);
wav.writeUInt32LE(sr*4,28);
wav.writeUInt16LE(4,32);
wav.writeUInt16LE(16,34);
wav.write('data',36);
wav.writeUInt32LE(frames*4,40);
const notes=[60,67,72,76,62,69,74,77,64,71,76,79,59,66,71,74];
for(let i=0;i<frames;++i) {
    const t=i/sr;
    let v=0;
    for(const [k,n] of notes.entries()) {
        const d=t-.25*k;
        if(d<0 || d>1.8) continue;
        const ph=2*Math.PI*440*2**((n-69)/12)*d;
        const env=Math.min(1,d*180)*Math.exp(-5.4*d)*(k%4===0?.56:.4);
        v+=env*(Math.sin(ph)+.28*Math.sin(2.004*ph)+.14*Math.sin(3.008*ph));
    }
    const s=Math.round(32767*Math.min(1,(4-t)*8)*Math.tanh(v));
    wav.writeInt16LE(s,44+4*i);
    wav.writeInt16LE(s,46+4*i);
}
writeFileSync(process.argv[2],wav);
