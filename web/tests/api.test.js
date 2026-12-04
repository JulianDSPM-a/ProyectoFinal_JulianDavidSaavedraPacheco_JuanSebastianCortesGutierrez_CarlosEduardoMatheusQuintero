import test from 'node:test';
import assert from 'node:assert/strict';
import { makeApp } from '../server/app.js';
import { validateSubscription } from '../server/validation.js';
const env={DEVICE_TOKEN:'d'.repeat(64),DASHBOARD_TOKEN:'p'.repeat(64),CONTACT_TOKEN:'c'.repeat(64)};
const frame={seq:2,uptimeMs:6000,level:42,state:3,countdown:0,dropped:0,gas:true,presence:false,recentPresence:false,valveClosed:true,rearmReady:false};
class MemoryStore {
 constructor(){this.data=new Map();this.events=[];this.subs=[{id:'p',role:'primary',subscription:{endpoint:'primary'}},{id:'c',role:'contact',subscription:{endpoint:'contact'}}];this.locks=new Set();}
 async rate(){return true;} async get(k){return this.data.get(k)||null;} async set(k,v){this.data.set(k,v);} async subscriptions(){return this.subs;}
 async history(){return this.events;} async record(e){if(!this.data.has(e.id)){this.data.set(e.id,e);this.events.push(e);}return JSON.stringify(this.data.get(e.id));}
 async lock(id){if(this.locks.has(id))return null;this.locks.add(id);return 'OK';} async unlock(id){this.locks.delete(id);} async remove(id){this.subs=this.subs.filter(s=>s.id!==id);}
}
async function call(app,path,role,body,method='POST'){
 const req={url:'/api/'+path,method,headers:{authorization:'Bearer '+(env[role]||'bad')},body};
 let status,data;const res={setHeader(){},status(n){status=n;return this;},json(d){data=d;}};
 await app(req,res);return {status,data};
}
test('auth protects sensor events, contact cannot inject',async()=>{
 const app=makeApp({env,store:new MemoryStore(),sendPush:async()=>{}});
 assert.equal((await call(app,'events','CONTACT_TOKEN',{...frame,code:2,id:'event_0002'})).status,403);
 assert.equal((await call(app,'events','bad',{})).status,401);
 assert.equal((await call(app,'events','DEVICE_TOKEN',{...frame,code:3,id:'bad'})).status,400);
});
test('normal only primary, urgent all; retries do not resend accepted deliveries',async()=>{
 const store=new MemoryStore(),sent=[];const app=makeApp({env,store,sendPush:async s=>sent.push(s.endpoint)});
 const normal={...frame,code:2,id:'event_0002'};
 assert.equal((await call(app,'events','DEVICE_TOKEN',normal)).status,200);
 await call(app,'events','DEVICE_TOKEN',normal);assert.deepEqual(sent,['primary']);
 const urgent={...frame,code:3,id:'event_0003'};
 await call(app,'events','DEVICE_TOKEN',urgent);assert.deepEqual(sent,['primary','primary','contact']);
 assert.equal(store.events.length,2);
 assert.equal((await call(app,'events','DEVICE_TOKEN',{...urgent,level:99})).status,409);
});
test('failed delivery retries only outstanding subscriber',async()=>{
 const store=new MemoryStore(),sent=[];let fail=true;
 const app=makeApp({env,store,sendPush:async s=>{sent.push(s.endpoint);if(s.endpoint==='contact'&&fail)throw new Error('offline');}});
 const e={...frame,code:3,id:'retry_0003'};
 assert.equal((await call(app,'events','DEVICE_TOKEN',e)).status,503);fail=false;
 assert.equal((await call(app,'events','DEVICE_TOKEN',e)).status,200);
 assert.deepEqual(sent,['primary','contact','contact']);
});
test('expired subscriptions removed and accepted event is not blocked',async()=>{
 const store=new MemoryStore();const app=makeApp({env,store,sendPush:async()=>{throw Object.assign(new Error(),{statusCode:410});}});
 assert.equal((await call(app,'events','DEVICE_TOKEN',{...frame,code:3,id:'expire_0003'})).status,200);assert.equal(store.subs.length,0);
});
test('SSRF and invalid keys rejected',()=>{
 const sub=endpoint=>({name:'Persona',subscription:{endpoint,keys:{p256dh:'a'.repeat(87),auth:'b'.repeat(22)}}});
 assert.throws(()=>validateSubscription(sub('http://127.0.0.1/secret')));
 assert.throws(()=>validateSubscription(sub('https://fcm.googleapis.com.evil.test/x')));
 assert.throws(()=>validateSubscription(sub('https://user:pass@fcm.googleapis.com/x')));
 assert.equal(validateSubscription(sub('https://fcm.googleapis.com/x')).name,'Persona');
});
test('heartbeat records FPGA freshness without creating alarm history',async()=>{
 const store=new MemoryStore(),app=makeApp({env,store,sendPush:async()=>{}});
 assert.equal((await call(app,'heartbeat','DEVICE_TOKEN',{frame,fpgaOnline:false})).status,200);
 const r=await call(app,'status','DASHBOARD_TOKEN',undefined,'GET');
 assert.equal(r.data.status.fpgaOnline,false);assert.equal(r.data.events.length,0);
});
test('config accepts Redis credentials injected by the Vercel Marketplace', async () => {
 const productionEnv = {
  ...env, VAPID_PUBLIC_KEY: 'public', VAPID_PRIVATE_KEY: 'private', VAPID_SUBJECT: 'mailto:team@example.com',
  KV_REST_API_URL: 'https://test.upstash.io', KV_REST_API_TOKEN: 'marketplace-token',
 };
 const config = await call(makeApp({env: productionEnv}), 'config', undefined, undefined, 'GET');
 assert.deepEqual(config.data, {publicKey: 'public', configured: true, deviceId: 'zybo-gas-01'});
 delete productionEnv.KV_REST_API_TOKEN;
 productionEnv.UPSTASH_REDIS_REST_TOKEN = 'another-database';
 const incomplete = await call(makeApp({env: productionEnv}), 'config', undefined, undefined, 'GET');
 assert.equal(incomplete.data.configured, false);
});
