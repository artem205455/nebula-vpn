import {test} from 'node:test';
import assert from 'node:assert/strict';
import {mkdtempSync,writeFileSync,readFileSync,rmSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {createApi} from '../api.mjs';
const key=n=>Buffer.alloc(32,n).toString('base64');
test('authenticated enroll, idempotency, persistence, validation and revoke',async()=>{
 const dir=mkdtempSync(join(tmpdir(),'nebula-')),file=join(dir,'peers.json');
 writeFileSync(file,'[]');const calls=[]; const token='a'.repeat(64);
 const server=createApi({token,stateFile:file,serverPublicKey:key(1),endpoint:'127.0.0.1:20021',run:a=>calls.push(a)});
 await new Promise(r=>server.listen(0,'127.0.0.1',r));
 const base='http://127.0.0.1:'+server.address().port;
 const post=(route,k,auth=true)=>fetch(base+route,{method:'POST',headers:{'Content-Type':'application/json',Authorization:auth?'Bearer '+token:'wrong'},body:JSON.stringify({publicKey:k})});
 try{
 assert.equal((await post('/v1/enroll',key(2),false)).status,401);
 assert.equal((await post('/v1/enroll','bad')).status,400);
 assert.equal((await post('/v1/enroll',key(1))).status,400);
 let reply=await post('/v1/enroll',key(2));assert.equal(reply.status,200);assert.equal((await reply.json()).address,'10.66.66.2/32');
 assert.equal((await post('/v1/enroll',key(2))).status,200);assert.equal(calls.length,1);
 assert.equal((await (await post('/v1/enroll',key(3))).json()).address,'10.66.66.3/32');
 assert.equal(JSON.parse(readFileSync(file)).length,2);
 assert.equal((await post('/v1/revoke',key(2))).status,200);
 assert.equal(JSON.parse(readFileSync(file)).length,1);
 } finally {await new Promise(r=>server.close(r));rmSync(dir,{recursive:true});}
});

test('restores persisted peer mappings and rolls back failed enrollment',async()=>{
 const dir=mkdtempSync(join(tmpdir(),'nebula-')),file=join(dir,'peers.json');
 writeFileSync(file,JSON.stringify([{publicKey:key(5),slot:7}]));let calls=[];
 const token='b'.repeat(64);
 const server=createApi({token,stateFile:file,serverPublicKey:key(1),endpoint:'127.0.0.1:20021',run:a=>{calls.push(a);if(a.includes(key(6)))throw Error('wg failure');}});
 assert.deepEqual(calls[0],['set','nebula0','peer',key(5),'allowed-ips','10.66.66.7/32']);
 await new Promise(r=>server.listen(0,'127.0.0.1',r));
 const base='http://127.0.0.1:'+server.address().port;
 try{
   const headers={'Content-Type':'application/json',Authorization:'Bearer '+token};
   const response=await fetch(base+'/v1/enroll',{method:'POST',headers,body:JSON.stringify({publicKey:key(6)})});
   assert.equal(response.status,500);
   assert.equal(JSON.parse(readFileSync(file)).length,1);
   const peers=await (await fetch(base+'/v1/peers',{headers})).json();
   assert.deepEqual(peers.peers,[{publicKey:key(5),slot:7}]);
 } finally {await new Promise(r=>server.close(r));rmSync(dir,{recursive:true});}
});
