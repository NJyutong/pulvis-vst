// Check installed plugin resources and obvious accidental key inclusion.
import {readFileSync,readdirSync} from 'node:fs'
import {join,extname} from 'node:path'
import {strict as assert} from 'node:assert'
const resources={
 'Pulvis-PSAL-1.0.txt':'LICENSE',
 'LICENSE.zh-CN.txt':'docs/licensing/LICENSE.zh-CN.md',
 'LICENSE.ru.txt':'docs/licensing/LICENSE.ru.md',
 'Monocypher.txt':'licenses/Monocypher.txt',
 'Csound-LGPL.txt':'licenses/Csound-LGPL.txt',
 'Pulvis-Pro-MIT.txt':'licenses/Pulvis-Pro-MIT.txt'
}
function scan(dir){
 for(const f of readdirSync(dir,{withFileTypes:true})){
  const path=join(dir,f.name)
  if(f.isDirectory()){scan(path);continue}
  assert(f.isFile(),path)
  assert(!['.p8','.key','.pem','.p12','.pfx','.pulvislicense','.jwk','.dpapi'].includes(extname(path).toLowerCase()),path)
  const data=readFileSync(path)
  for(const s of ['PRIVATE KEY-----','issuer.mjs','BEGIN OPENSSH PRIVATE']){
   assert(!data.includes(s)&&!data.includes(Buffer.from(s,'utf16le')),path)
  }
 }
}
const root=process.argv[2]
assert(root)
for(const name of ['Pulvis Freeze FX','Pulvis Grain Osc','Pulvis Grain Sample']){
 const path=join(root,name+'.vst3')
 scan(path)
 const modulePath=process.platform==='darwin'?join(path,'Contents','MacOS',name):join(path,'Contents','x86_64-win',name+'.vst3')
 const official=readFileSync('CMakeLists.txt','utf8').match(/pulvis-01=[0-9a-f]{64}/)?.[0]
 assert(official&&readFileSync(modulePath).includes(official),'Missing official verification key in '+name)
 const licenses=join(path,'Contents','Resources','licenses')
 for(const [file,source] of Object.entries(resources)){
  assert(readFileSync(join(licenses,file)).equals(readFileSync(source)),file)
 }
 const names=readdirSync(licenses)
 assert(!names.includes('Pulvis-GPL-3.0.txt'))
 for(const file of ['CSOUND-NOTICES.txt','Csound-source.zip','Steinberg-MIT.txt'])assert(names.includes(file),file)
 console.log('PASS license resources and key marker scan',name)
}
