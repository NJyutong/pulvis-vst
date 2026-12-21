import assert from 'node:assert/strict'
import {generateKeyPairSync,sign} from 'node:crypto'
import {spawnSync} from 'node:child_process'
import {mkdtempSync,writeFileSync,rmSync} from 'node:fs'
import {tmpdir} from 'node:os'
import {join} from 'node:path'
import {issue,inspect,publicHex} from '../tools/license-issuer/issuer.mjs'
const exe=process.argv[2]
assert(exe)
const {privateKey,publicKey}=generateKeyPairSync('ed25519')
const ring='next='+publicHex(generateKeyPairSync('ed25519').publicKey)+';active='+publicHex(publicKey)
const now=Math.floor(Date.now()/1000)-10
const input={key:'active',holder:'微粒 · Музыка',type:'artist',scope:'artist:example',agreement:'ref-1',min:'1.0.0',max:'1.0.0'}
function run(args,input){
 const r=spawnSync(exe,args,{input,encoding:'utf8'})
 assert.equal(r.status,0,String(r.error||r.stderr||r.status))
 return r.stdout.trim()
}
const status=(file,when=now,keys=ring)=>Number(run([keys,String(when)],file).split(' ')[0])
const file=issue(input,privateKey,now)
assert.equal(inspect(file,publicKey,'active').holder,input.holder)
assert.equal(status(file),2)
assert.equal(status(file,now+1e8),2)
assert.equal(status(file,now-1),7)
assert.equal(status(file,now,''),4)
assert.equal(status(file,now,'active='+publicHex(generateKeyPairSync('ed25519').publicKey)),5)
assert.equal(status(file.subarray(0,-1)),3)
assert.equal(status(Buffer.alloc(4097)),3)
assert.equal(status(file.toString().replace('ref-1','ref-2')),5)
function changed(field,value){
 const lines=file.toString().split('\n').slice(0,12)
 lines[field]=value
 const body=lines.join('\n')+'\n'
 return body+sign(null,Buffer.from(body),privateKey).toString('hex')+'\n'
}
for(const [field,value,expected] of [[0,'pulvislicense/2',10],[5,'other',6],[6,'studio:sample',6],[6,'artist:',6],[10,'1.1.0',6],[11,'0.9.9',6],[11,'1.x.0',6],[8,String(now+20),6],[9,'',3],[3,'',3],[2,'xyz',3]])
 assert.equal(status(changed(field,value)),expected,value)
for(const type of ['project','studio','enterprise','oem']){
 const expires=['enterprise','oem'].includes(type)?String(now+100):''
 const data=issue({...input,type,scope:type+':scope',expires},privateKey,now)
 assert.equal(status(data),2)
 if(expires)assert.equal(status(data,now+100),8)
}
const dir=mkdtempSync(join(tmpdir(),'pulvis-license-'))
try{
 const path=join(dir,'valid.pulvislicense')
 writeFileSync(path,file)
 writeFileSync(join(dir,'broken.pulvislicense'),'broken')
 run([ring,join(dir,'active.pulvislicense'),path])
}finally{rmSync(dir,{recursive:true,force:true})}
console.log('PASS offline Ed25519, scope, version, expiry, rotation, free modes, import, persistence, rejection and removal')
