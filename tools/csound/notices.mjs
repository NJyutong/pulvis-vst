import { readFileSync,writeFileSync } from 'node:fs'
const read=p=>readFileSync(p,'utf8')
let out = `Csound 7.0.0 • Pulvis reduced runtime • Windows x64 only
Csound and deprecated opcode module, copyright their respective contributors
LGPL-2.1-or-later. See COPYING and AUTHORS. Internal mpadec decoder
copyright (C) 2002-2004 Dmitriy Startsev. No external libsndfile codec stack.
These components retain their own licenses. You may modify the work for
your own use and reverse engineer it to debug those modifications. You may
replace the DLLs with interface-compatible versions. With hosts closed,
replace Contents/Resources/csound/csound7_64.dll and the corresponding
opcodes/deprecated.dll in a local copy. Keep matching originals for rollback.
See the accompanying source package for complete sources and build scripts.
`
for(const path of ['OOps/pffft.c','OOps/random.c','OOps/str_ops.c','Opcodes/lfsr.cpp','InOut/alphanumcmp.c','InOut/libmpadec/mp3dec.c','Opcodes/deprecated.c']){
 const src=read('source/'+path)
 const comments=src.match(/\/\*[\s\S]*?\*\/|(?:^\/\/[^\n]*\n)+/gm).filter(c=>/copyright|permission is hereby|lesser general public license/i.test(c))
 if(!comments.length) throw Error(path)
 out+='\n\n'+path+'\n'+comments.join('\n')
}
for(const p of ['dirent/LICENSE','source/third_party/yyjson/LICENSE','source/AUTHORS','source/COPYING']) out+='\n\n'+p+'\n'+read(p)
writeFileSync('CSOUND-NOTICES.txt',out)


