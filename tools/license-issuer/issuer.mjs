import {createPrivateKey,createPublicKey,randomBytes,sign,verify} from 'node:crypto'
import {readFileSync,writeFileSync,mkdirSync,readdirSync,realpathSync} from 'node:fs'
import {join,resolve,relative,isAbsolute} from 'node:path'
import {fileURLToPath} from 'node:url'

const names=['schema','key','id','holder','type','product','scope','issued','expires','agreement','min','max','binding']
const types=['project','artist','studio','enterprise','oem']
function check(ok,reason){if(!ok)throw new Error(reason)}
const token=s=>typeof s==='string' && /^[a-zA-Z0-9._-]{1,64}$/.test(s)
const epoch=s=>/^[1-9][0-9]{0,11}$/.test(s)&&Number(s)<=253402300799
function version(s){
  const parts=s.split('.')
  check(parts.length===3&&parts.every(n=>/^(0|[1-9][0-9]{0,4})$/.test(n)&&+n<=65535),'Invalid version')
  return parts.reduce((v,n)=>v*65536+Number(n),0)
}
function payload(r){
  check(names.every(k=>typeof r[k]==='string'&&!/[\r\n]/.test(r[k])),'Invalid certificate fields')
  check(r.schema==='pulvislicense/3'&&r.product==='pulvis-vst','Schema or product mismatch')
  check(/^[0-9a-f]{32}\.[0-9a-f]{32}\.[0-9a-f]{32}$/.test(r.binding),'Invalid installation binding')
  check(token(r.key)&&token(r.agreement)&&/^[0-9a-f]{32}$/.test(r.id),'Invalid identifier')
  check(r.holder.length&&Buffer.byteLength(r.holder)<=160&&r.holder===r.holder.trim()&&
    Buffer.from(r.holder).toString()===r.holder&&!/[\p{Cc}\u2028-\u202e\u2066-\u2069\ufeff]/u.test(r.holder),'Invalid display name')
  check(types.includes(r.type)&&r.scope.startsWith(r.type+':')&&token(r.scope.slice(r.type.length+1)),'Invalid scope')
  check(epoch(r.issued)&&(!r.expires||(['enterprise','oem'].includes(r.type)&&epoch(r.expires)&&+r.expires>+r.issued)),'Invalid validity period')
  check(version(r.min)<=version(r.max),'Inverted version range')
  return Buffer.from(names.map(k=>r[k]).join('\n')+'\n')
}
export function issue(input,privateKey,now=Math.floor(Date.now()/1000)){
  check(privateKey.type==='private'&&privateKey.asymmetricKeyType==='ed25519','Expected Ed25519 signing key')
  const {key,holder,type,scope,expires='',agreement,min,max,binding}=input
  const r={schema:'pulvislicense/3',key,id:randomBytes(16).toString('hex'),holder,type,product:'pulvis-vst',scope,issued:String(now),expires,agreement,min,max,binding}
  const body=payload(r)
  return Buffer.concat([body,Buffer.from(sign(null,body,privateKey).toString('hex')+'\n')])
}
export function inspect(bytes,publicKey,keyId){
  check(bytes.length<=4096&&publicKey.asymmetricKeyType==='ed25519'&&publicKey.type==='public','Invalid input or public key')
  const lines=bytes.toString('utf8').split('\n')
  check(lines.length===15&&lines.pop()==='','Damaged certificate')
  const sig=lines.pop()
  const r=Object.fromEntries(names.map((k,i)=>[k,lines[i]]))
  const body=payload(r)
  check(r.key===keyId&&/^[a-f0-9]{128}$/.test(sig)&&bytes.equals(Buffer.concat([body,Buffer.from(sig+'\n')]))&&
    verify(null,body,publicKey,Buffer.from(sig,'hex')),'Invalid signature or key ID')
  return r
}
export function publicHex(key){
  check(key.type==='public'&&key.asymmetricKeyType==='ed25519','Ed25519 public key required')
  return Buffer.from(key.export({format:'jwk'}).x,'base64url').toString('hex')
}
function outsideRepo(path){
  const root=realpathSync(fileURLToPath(new URL('../../',import.meta.url)))
  const rel=relative(root,realpathSync(path))
  check(isAbsolute(rel)||rel.startsWith('../')||rel.startsWith('..\\'),'Keep issuer data outside the repository')
}
function cli([cmd,keyPath,id,path,arg]){
  check(keyPath&&token(id),'Expected command, external key path and key ID')
  if(keyPath!=='-')outsideRepo(keyPath)
  if(cmd==='issue'){
    check(path&&arg,'Specify record JSON and registry directory')
    outsideRepo(path)
    const input=JSON.parse(readFileSync(path,'utf8'))
    check(input.key===id,'Record key ID mismatch')
    const pem=readFileSync(keyPath==='-'?0:keyPath)
    const encrypted=pem.includes('ENCRYPTED PRIVATE KEY')
    check(!encrypted||keyPath!=='-','Use a file for encrypted PEM input')
    const passphrase=encrypted?readFileSync(0,'utf8').replace(/\r?\n$/,''):undefined
    const secret=createPrivateKey({key:pem,passphrase})
    const data=issue(input,secret)
    const r=inspect(data,createPublicKey(secret),id)
    mkdirSync(arg,{recursive:true,mode:0o700})
    outsideRepo(arg)
    const file=join(arg,r.id+'.pulvislicense')
    writeFileSync(file,data,{flag:'wx',mode:0o600})
    console.log(file)
    return
  }
  const pubBytes=readFileSync(keyPath)
  check(pubBytes.includes('BEGIN PUBLIC KEY'),'Supply only the public key for this command')
  const pub=createPublicKey(pubBytes)
  if(cmd==='public')return console.log(id+'='+publicHex(pub))
  const read=f=>inspect(readFileSync(f),pub,id)
  if(cmd==='verify')return console.log(JSON.stringify(read(path)))
  check(cmd==='query'||cmd==='export','Use issue, public, verify, query or export')
  outsideRepo(path)
  const rows=readdirSync(path).filter(f=>/^[0-9a-f]{32}\.pulvislicense$/.test(f)).map(f=>{
    const row=read(join(path,f))
    check(f===row.id+'.pulvislicense','Registry ID mismatch')
    return row
  })
  console.log(JSON.stringify(cmd==='query'&&arg?rows.filter(r=>[r.agreement,r.holder,r.id,r.binding,r.binding.slice(0,32)].includes(arg)):rows,null,2))
}
if(process.argv[1]&&resolve(process.argv[1])===fileURLToPath(import.meta.url)){
  try{cli(process.argv.slice(2))}catch(e){console.error(e.message);process.exitCode=1}
}
