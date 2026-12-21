import fs from 'node:fs'
import {execFileSync} from 'node:child_process'
import {relative} from 'node:path'
import {createHash} from 'node:crypto'
import assert from 'node:assert/strict'
const hash=b=>createHash('sha256').update(b).digest('hex')
const cache=fs.readFileSync('build/CMakeCache.txt','utf8')
for(const opt of ['USE_LIBSNDFILE','USE_LIBSAMPLERATE','USE_GETTEXT','USE_CURL','USE_WASMTIME','USE_VCPKG','USE_STATIC_DEPS'])
 assert(cache.includes(opt+':BOOL=OFF'),opt)
const old=/libsndfile-\d|libmpg123|LAME3\.|libopus \d|libFLAC \d|Xiph.Org libVorbis|libsamplerate-\d|libogg/i
const hashes={}
for(const [src,dest] of [['csound64.dll','csound7_64.dll'],['deprecated.dll','opcodes/deprecated.dll']]){
 const bytes=fs.readFileSync('build/Release/'+src)
 assert.equal(old.exec(bytes.toString('latin1')),null)
 hashes[dest]=hash(bytes)
}
const project=fs.readFileSync('build/csound64.vcxproj','utf8')
const files=Array.from(project.matchAll(/<ClCompile Include="([^"]+)"/g),m=>m[1])
assert(files.length>200)
const digest=p=>hash(fs.readFileSync(p))
const manifest=files.map(f=>[relative(process.cwd(),f).replaceAll('\\','/'),digest(f)])
assert.equal(digest("csound.tar"),"4985363d8a4ad762e5ac9482da8dc1d9857920cee66705a0e7296049fd4e5eab")
assert.equal(digest('dirent/include/dirent.h'),'17fc5dbec16f6ccea8c9a90fb5ee1c4a86b19347903fc3ed119922db4eadf05a')
assert.equal(digest('dirent/LICENSE'),'aeaa7ce50eac5a580d3df83a8350c274971512c1404e75930caaff19906ec75f')
assert(/CMAKE_MSVC_RUNTIME_LIBRARY:[^=]+=MultiThreaded\r?\n/.test(cache))
// Fail closed if a compiled upstream file differs from the source delivery.
const tmp=fs.mkdtempSync('verify-')
fs.mkdirSync(tmp+'/source')
execFileSync('tar.exe',['-xf','csound.tar','-C',tmp+'/source','--exclude','platform/wasm-wasi/browser/tests/*'])
for(const [path,sum] of [...manifest,['source/Opcodes/deprecated.c',digest('source/Opcodes/deprecated.c')]]){
 if(/^build\/csound_(orclex|orcparse|prelex|prslex)\.c$/.test(path))continue
 assert(path.startsWith('source/'),path)
 assert.equal(digest(tmp+'/'+path),sum,path)
}
fs.writeFileSync('windows-evidence.json',JSON.stringify({hashes,manifest},null,2))
execFileSync(process.execPath,["notices.mjs"])
const dir='sdk/'
for(const p of ['bin','plugins64','include/csound'])fs.mkdirSync(dir+p,{recursive:true})
for(const [src,dest] of [['csound64.dll','bin/csound7_64.dll'],['deprecated.dll','plugins64/deprecated.dll']]){
 const file='build/Release/'+src
 assert.equal(digest(file),hashes[dest.replace('plugins64/','opcodes/').replace('bin/','')])
 fs.copyFileSync(file,dir+dest)
}
for(const base of ['source/include/','build/include/'])
 for(const f of fs.readdirSync(base)) if(/\.h(pp)?$/.test(f))fs.copyFileSync(base+f,dir+'include/csound/'+f)
fs.copyFileSync('CSOUND-NOTICES.txt',dir+'CSOUND-NOTICES.txt')
fs.copyFileSync('source/COPYING','COPYING')
fs.copyFileSync('source/AUTHORS','AUTHORS')
const members=['csound.tar','dirent/include/dirent.h','dirent/LICENSE','COPYING','AUTHORS','SOURCE-README.txt','CSOUND-NOTICES.txt','rebuild.ps1','notices.mjs','windows-evidence.json']
execFileSync('tar.exe',['-a','-cf',dir+'Csound-source.zip',...members])
execFileSync('tar.exe',['-xf',dir+'Csound-source.zip','-C',tmp])
for(const f of members) assert.equal(digest(f),digest(tmp+'/'+f))
const delivery={}
for(const path of ['bin/csound7_64.dll','plugins64/deprecated.dll','CSOUND-NOTICES.txt','Csound-source.zip'])delivery[path]=digest(dir+path)
fs.writeFileSync(dir+'delivery.json',JSON.stringify(delivery,null,2))
console.log(delivery)
