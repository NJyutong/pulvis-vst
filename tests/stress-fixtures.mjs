import fs from 'node:fs';
import path from 'node:path';
const dir=process.argv[2];
fs.mkdirSync(dir,{recursive:true});
const rate=192000, seconds=58, channels=8, frames=rate*seconds;
const align=channels*3, dataSize=frames*align, total=256*1024*1024;
for(const [name,value] of [['old',0.08],['new',0.24]]){
  const fd=fs.openSync(path.join(dir,name+'.wav'),'w');
  try {
    const h=Buffer.alloc(44);
    h.write('RIFF');h.writeUInt32LE(total-8,4);h.write('WAVEfmt ',8);
    h.writeUInt32LE(16,16);h.writeUInt16LE(1,20);h.writeUInt16LE(channels,22);
    h.writeUInt32LE(rate,24);h.writeUInt32LE(rate*align,28);h.writeUInt16LE(align,32);h.writeUInt16LE(24,34);
    h.write('data',36);h.writeUInt32LE(dataSize,40);fs.writeSync(fd,h);
    const frame=Buffer.alloc(align);
    for(let c=0;c<channels;c++) frame.writeIntLE(Math.round(value*8388608),c*3,3);
    const chunk=Buffer.alloc(align*32768,frame);
    for(let n=0;n<dataSize;n+=chunk.length) fs.writeSync(fd,chunk,0,Math.min(chunk.length,dataSize-n));
    const junk=Buffer.alloc(8);junk.write('JUNK');junk.writeUInt32LE(total-dataSize-52,4);
    fs.writeSync(fd,junk);fs.ftruncateSync(fd,total);
  } finally { fs.closeSync(fd); }
}
