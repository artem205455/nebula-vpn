import http from 'node:http';
import { timingSafeEqual } from 'node:crypto';
import { readFileSync, writeFileSync, renameSync } from 'node:fs';
import { execFileSync } from 'node:child_process';
import { pathToFileURL } from 'node:url';

const validKey = k => typeof k === 'string' && /^[A-Za-z0-9+/]{43}=$/.test(k) &&
  Buffer.from(k,'base64').length === 32 && Buffer.from(k,'base64').toString('base64') === k &&
  Buffer.from(k,'base64').some(b=>b!==0);
const equal = (a,b) => { const x=Buffer.from(a),y=Buffer.from(b); return x.length===y.length && timingSafeEqual(x,y); };
export function createApi({token, stateFile, serverPublicKey, endpoint, run, port=8787}) {
  if (!/^[a-f0-9]{64}$/.test(token) || !validKey(serverPublicKey)) throw Error('Invalid server configuration');
  let peers = JSON.parse(readFileSync(stateFile,'utf8'));
  if (!Array.isArray(peers) || peers.some(p=>!validKey(p.publicKey)||!Number.isInteger(p.slot)||p.slot<2||p.slot>254) ||
      new Set(peers.map(p=>p.slot)).size!==peers.length || new Set(peers.map(p=>p.publicKey)).size!==peers.length) throw Error('Invalid peer database');
  const save = next => {writeFileSync(stateFile+'.tmp',JSON.stringify(next),{mode:0o600});renameSync(stateFile+'.tmp',stateFile);};
  const address = slot => '10.66.66.'+slot+'/32';
  const apply = p => run(['set','nebula0','peer',p.publicKey,'allowed-ips',address(p.slot)]);
  for(const p of peers) apply(p);
  const server = http.createServer(async (req,res)=>{
    const reply=(status,obj)=>{res.writeHead(status,{'Content-Type':'application/json','Cache-Control':'no-store'});res.end(JSON.stringify(obj));};
    if(!equal(req.headers.authorization||'', 'Bearer '+token)) return reply(401,{error:'Unauthorized'});
    try {
      if(req.method==='GET' && req.url==='/v1/health') return reply(200,{ok:true});
      if(req.method==='GET' && req.url==='/v1/peers') return reply(200,{peers});
      if(req.method!=='POST'||!['/v1/enroll','/v1/revoke'].includes(req.url)) return reply(404,{error:'Not found'});
      if(!/^application\/json(?:;|$)/i.test(req.headers['content-type']||'')) return reply(415,{error:'JSON required'});
      let size=0; const chunks=[];
      for await(const chunk of req){size+=chunk.length;if(size>4096){reply(413,{error:'Payload too large'});req.destroy();return;}chunks.push(chunk);}
      let body;try{body=JSON.parse(Buffer.concat(chunks));}catch{return reply(400,{error:'Invalid JSON'});}
      if(!validKey(body?.publicKey)||body.publicKey===serverPublicKey) return reply(400,{error:'Invalid public key'});
      const publicKey=body.publicKey;
      let p=peers.find(x=>x.publicKey===publicKey);
      if(req.url==='/v1/revoke'){
        if(!p)return reply(404,{error:'Unknown peer'});
        const next=peers.filter(x=>x!==p);
        run(['set','nebula0','peer',publicKey,'remove']);
        try{save(next);}catch(e){apply(p);throw e;}
        peers=next;return reply(200,{ok:true});
      }
      if(!p){
        const slot=Array.from({length:253},(_,i)=>i+2).find(i=>!peers.some(x=>x.slot===i));
        if(!slot)return reply(409,{error:'No addresses available'});
        p={publicKey,slot};
        apply(p);
        try{save([...peers,p]);}catch(e){run(['set','nebula0','peer',publicKey,'remove']);throw e;}
        peers=[...peers,p];
      }
      return reply(200,{address:address(p.slot),serverPublicKey,endpoint,dns:['1.1.1.1','1.0.0.1'],mtu:1340});
    } catch {return reply(500,{error:'Server operation failed'});}
  });
  server.requestTimeout=10000;server.headersTimeout=5000;server.maxConnections=32;
  return server;
}
if(process.argv[1] && import.meta.url===pathToFileURL(process.argv[1]).href){
  const base='/etc/nebula-vpn';
  const cfg=JSON.parse(readFileSync(base+'/server.json','utf8'));
  const token=readFileSync(base+'/api.token','utf8').trim();
  const server=createApi({...cfg,token,stateFile:base+'/peers.json',run:args=>execFileSync('/usr/bin/wg',args,{timeout:5000,stdio:'ignore'})});
  server.listen(8787,'127.0.0.1',()=>console.log('Nebula API listening on loopback'));
}
