import { readFileSync,writeFileSync } from 'node:fs'
const read=p=>readFileSync(p,'utf8')
let out = `Csound 7.0.0 • Pulvis reduced runtime • macOS universal
Csound and deprecated opcode module, copyright their respective contributors
LGPL-2.1-or-later. See COPYING and AUTHORS. Internal mpadec decoder
copyright (C) 2002-2004 Dmitriy Startsev. No external libsndfile codec stack.
These components retain their own licenses. You may modify the work for
your own use and reverse engineer it to debug those modifications. You may
replace the libraries with compatible builds. Close the host and use a copy.
Build with Xcode, CMake 3.28+, Homebrew bison and flex, Node and zip.
Run bash rebuild-macos.sh after extracting Csound-source.zip in a new folder.
See packaging.yml for install_name_tool and ad hoc signing commands.
Replace Contents/Frameworks/libcsound.dylib and the opcode under
Contents/Resources/csound/opcodes in each VST3, including the AU embedded
VST3. Re-sign inside out. Keep matching originals for rollback.
See the accompanying source package for complete sources and build scripts.
`
for(const path of ['OOps/pffft.c','OOps/random.c','OOps/str_ops.c','Opcodes/lfsr.cpp','InOut/alphanumcmp.c','InOut/libmpadec/mp3dec.c','Opcodes/deprecated.c']){
 const src=read('source/'+path)
 const comments=src.match(/\/\*[\s\S]*?\*\/|(?:^\/\/[^\n]*\n)+/gm).filter(c=>/copyright|permission is hereby|lesser general public license/i.test(c))
 if(!comments.length) throw Error(path)
 out+='\n\n'+path+'\n'+comments.join('\n')
}
for(const p of ['source/third_party/yyjson/LICENSE','source/AUTHORS','source/COPYING']) out+='\n\n'+p+'\n'+read(p)
writeFileSync('CSOUND-NOTICES.txt',out)



