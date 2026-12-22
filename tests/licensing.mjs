import assert from 'node:assert/strict'
import {generateKeyPairSync,sign} from 'node:crypto'
import {spawnSync} from 'node:child_process'
import {mkdtempSync,writeFileSync,rmSync} from 'node:fs'
import {tmpdir} from 'node:os'
import {join} from 'node:path'
import {fileURLToPath} from 'node:url'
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
const dir=mkdtempSync(join(tmpdir(),'pulvis-license-'))
try{
const profile=join(dir,'active.pulvislicense')
input.binding=run(['identity',profile])
assert.match(input.binding,/^[0-9a-f]{32}\.[0-9a-f]{32}\.[0-9a-f]{32}$/)
assert.equal(run(['identity',profile]),input.binding)
assert.notEqual(run(['identity',join(dir,'other','active.pulvislicense')]),input.binding)
const installation=input.binding.slice(0,32)
const renamed=run(['bind',installation,'example-renamed-workstation'])+input.binding.slice(65)
assert.notEqual(renamed,input.binding)
assert.equal(renamed.slice(0,32),installation)
const status=(file,when=now,keys=ring,binding=input.binding)=>Number(run([keys,String(when),binding],file).split(' ')[0])
const file=issue(input,privateKey,now)
assert.equal(inspect(file,publicKey,'active').holder,input.holder)
assert.equal(status(file),2)
const delegate=generateKeyPairSync('ed25519')
const fields=file.toString().split('\n').slice(0,13)
fields[0]='pulvislicense/4'
fields[12]=publicHex(delegate.publicKey)
const signed=(msg,key)=>msg+sign(null,Buffer.from(msg),key).toString('hex')+'\n'
const grant=signed(fields.join('\n')+'\n',privateKey)
const online=signed(grant+input.binding+'\n',delegate.privateKey)
assert.equal(status(online),2)
for(const type of ['project','studio','enterprise','oem']){
 const variant=fields.slice()
 variant[4]=type
 variant[6]=type+':example'
 const delegated=signed(variant.join('\n')+'\n',privateKey)
 assert.equal(status(signed(delegated+input.binding+'\n',delegate.privateKey)),type==='project'?2:6)
}
assert.equal(status(grant),3)
assert.equal(status(online,now,ring,renamed),11)
assert.equal(status(online.replace(input.binding,renamed)),5)
assert.equal(status(signed(grant+input.binding+'\n',privateKey)),5)
assert.equal(status(signed(grant.replace('ref-1','ref-2')+input.binding+'\n',delegate.privateKey)),5)
assert.equal(status(online+'x'),3)
for(let i=0;i<98;i++){
 const code=input.binding
 const different=code.slice(0,i)+(code[i]==='0'?'1':'0')+code.slice(i+1)
 assert.equal(status(file,now,ring,different),11)
 assert.equal(status(file,now,ring,code.slice(0,i)+code.slice(i+1)),11)
}
assert.equal(status(file,now,ring,input.binding+'0'),11)
assert.equal(status(file,now,ring,renamed),11)
assert.equal(status(issue({...input,binding:renamed},privateKey,now),now,ring,renamed),2)
assert.throws(()=>issue({...input,binding:''},privateKey,now))
assert.equal(status(file,now+1e8),2)
assert.equal(status(file,now-1),7)
assert.equal(status(file,now,''),4)
assert.equal(status(file,now,'active='+publicHex(generateKeyPairSync('ed25519').publicKey)),5)
assert.equal(status(file.subarray(0,-1)),3)
assert.equal(status(Buffer.alloc(4097)),3)
assert.equal(status(file.toString().replace('ref-1','ref-2')),5)
function changed(field,value){
 const lines=file.toString().split('\n').slice(0,13)
 lines[field]=value
 const body=lines.join('\n')+'\n'
 return body+sign(null,Buffer.from(body),privateKey).toString('hex')+'\n'
}
for(const [field,value,expected] of [[0,'pulvislicense/2',10],[5,'other',6],[6,'studio:sample',6],[6,'artist:',6],[10,'1.1.0',6],[11,'0.9.9',6],[11,'1.x.0',6],[8,String(now+20),2],[9,'',3],[3,'',3],[2,'xyz',3],[12,'',11]])
 assert.equal(status(changed(field,value)),expected,value)
for(const type of ['artist','project','studio','enterprise','oem']){
 const expires=String(now+100)
 const data=issue({...input,type,scope:type+':scope',expires},privateKey,now)
 assert.equal(status(data),2)
 if(expires)assert.equal(status(data,now+100),8)
}
 const path=join(dir,'valid.pulvislicense')
 writeFileSync(path,file)
 const serial=inspect(file,publicKey,'active').id
 for(const [name,id,revision,action] of [['stop',serial,1,'revoke'],['again',serial,2,'restore'],['other','0'.repeat(32),1,'revoke']]){
   const body=['pulvis-status/1','active',id,String(revision),action,''].join('\n')
   const record=body+sign(null,Buffer.from(body),privateKey).toString('hex')+'\n'
   writeFileSync(join(dir,name+'.pulvisstatus'),record)
   if(name==='stop')writeFileSync(join(dir,'bad.pulvisstatus'),record.replace('revoke','restore'))
 }
 run(['updates',ring,profile,path])
 writeFileSync(join(dir,'broken.pulvislicense'),'broken')
 run([ring,join(dir,'active.pulvislicense'),path])
 const cli=fileURLToPath(new URL('../tools/license-issuer/issuer.mjs',import.meta.url))
 const pub=join(dir,'public.pem'),record=join(dir,'request.json'),registry=join(dir,'registry')
 writeFileSync(pub,publicKey.export({format:'pem',type:'spki'}))
 writeFileSync(record,JSON.stringify(input))
 function invoke(args,bytes){
   const result=spawnSync(process.execPath,[cli,...args],{input:bytes,encoding:'utf8'})
   assert.equal(result.status,0,'Issuer command failed: '+args[0])
   return result.stdout.trim()
 }
 const issued=invoke(['issue','-','active',record,registry],privateKey.export({format:'pem',type:'pkcs8'}))
 assert.equal(invoke(['public',pub,'active']),'active='+publicHex(publicKey))
 const row=JSON.parse(invoke(['verify',pub,'active',issued]))
 assert.equal(row.holder,input.holder)
 assert.deepEqual(JSON.parse(invoke(['query',pub,'active',registry,input.agreement])),[row])
 assert.deepEqual(JSON.parse(invoke(['export',pub,'active',registry])),[row])
 run([ring,join(dir,'active.pulvislicense'),issued])
 assert.equal(run(['identity',profile]),input.binding)
}finally{rmSync(dir,{recursive:true,force:true})}
console.log('PASS offline cache, remote scope, revoke, restore, replay rejection, offline Ed25519, scope, version, expiry, rotation, free IDs, rename, rebind, issuer CLI, import, persistence, rejection and removal')
