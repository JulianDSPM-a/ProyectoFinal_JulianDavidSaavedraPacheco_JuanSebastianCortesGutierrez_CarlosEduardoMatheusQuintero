import { createHash, timingSafeEqual, randomUUID } from 'node:crypto';
import webpush from 'web-push';
import { RedisStore } from './store.js';
import { HttpError, validateFrame, validateSubscription, eventNames, recipientsFor } from './validation.js';
const hash=s=>createHash('sha256').update(s).digest('hex');
function equal(a,b) { return Boolean(b && b.length>=32 && a && timingSafeEqual(Buffer.from(hash(a)),Buffer.from(hash(b)))); }
export function makeApp({env=process.env,store=new RedisStore(env),sendPush}={}) {
  const push=sendPush || (async(s,payload)=> {
    if(!env.VAPID_PUBLIC_KEY || !env.VAPID_PRIVATE_KEY || !env.VAPID_SUBJECT) throw new HttpError(503,'Faltan las claves VAPID');
    return webpush.sendNotification(s,JSON.stringify(payload),{vapidDetails:{subject:env.VAPID_SUBJECT,publicKey:env.VAPID_PUBLIC_KEY,privateKey:env.VAPID_PRIVATE_KEY},TTL:3600,urgency:'high',timeout:5000});
  });
  return async function route(req,res) {
    res.setHeader('Cache-Control','no-store');
    try {
      const path=(req.query?.route || new URL(req.url,'http://localhost').pathname.replace(/^\/api\/?/,'')).replace(/^\//,'');
      const token=String(req.headers.authorization||'').replace(/^Bearer /,'');
      const role=equal(token,env.DASHBOARD_TOKEN)?'primary':equal(token,env.CONTACT_TOKEN)?'contact':equal(token,env.DEVICE_TOKEN)?'device':null;
      let body=req.body;
      if(typeof body==='string') { try { body=JSON.parse(body); } catch { throw new HttpError(400,'JSON inválido'); } }
      const reply=(code,data)=>res.status(code).json(data);
      if (path === 'config' && req.method === 'GET') {
        return reply(200, {
          publicKey: env.VAPID_PUBLIC_KEY || '',
          configured: Boolean(store.configured && env.DEVICE_TOKEN && env.DASHBOARD_TOKEN &&
            env.CONTACT_TOKEN && env.VAPID_PUBLIC_KEY && env.VAPID_PRIVATE_KEY && env.VAPID_SUBJECT),
          deviceId: env.DEVICE_ID || 'zybo-gas-01',
        });
      }
      if(!role) throw new HttpError(401,'Clave de acceso incorrecta');
      const devicePath=path==='events' || path==='heartbeat';
      if(devicePath && role!=='device') throw new HttpError(403,'Solo el detector puede registrar lecturas');
      if(!devicePath && role==='device') throw new HttpError(403,'Acceso reservado a personas');
      if(req.method!=='GET' && !await store.rate(hash(token).slice(0,16),devicePath?120:15,60)) throw new HttpError(429,'Espera un minuto antes de reintentar');
      if(path==='status' && req.method==='GET') {
        const [status,events,subs]=await Promise.all([store.get('gas:status'),store.history(),store.subscriptions()]);
        return reply(200,{status,events,role,contacts:subs.map(({id,name,role})=>({id,name,role}))});
      }
      if(path==='heartbeat' && req.method==='POST') {
        const frame=validateFrame(body?.frame);
        if(typeof body.fpgaOnline!=='boolean') throw new HttpError(400,'Falta estado del enlace');
        await store.set('gas:status',{...frame,fpgaOnline:body.fpgaOnline,receivedAt:new Date().toISOString(),deviceId:env.DEVICE_ID||'zybo-gas-01'});
        return reply(200,{ok:true});
      }
      if(path==='subscriptions' && req.method==='POST') {
        const data=validateSubscription(body), id=hash(data.subscription.endpoint);
        if(!await store.subscribe(id,{...data,id,role,createdAt:new Date().toISOString()})) throw new HttpError(409,'Límite de 20 navegadores alcanzado');
        return reply(200,{ok:true,id,role});
      }
      if(path==='subscriptions' && req.method==='DELETE') {
        const id=hash(String(body?.endpoint||''));
        await store.remove(id); return reply(200,{ok:true});
      }
      if(path==='test' && req.method==='POST') {
        const id=hash(String(body?.endpoint||''));
        const sub=(await store.subscriptions()).find(s=>s.id===id);
        if(!sub) throw new HttpError(404,'Activa las notificaciones en este navegador primero');
        await push(sub.subscription,{title:'GasGuard · prueba',body:'Este navegador está listo para recibir avisos.',tag:`test-${Date.now()}`,url:'/'});
        return reply(200,{ok:true});
      }
      if(path==='events' && req.method==='POST') {
        const e=validateFrame(body,true), lease=randomUUID();
        if(!await store.lock(e.id,lease)) throw new HttpError(503,'Evento en procesamiento; reintenta');
        try {
          const stored=JSON.parse(await store.record({...e,receivedAt:new Date().toISOString()}));
          if(JSON.stringify(validateFrame(stored,true))!==JSON.stringify(e)) throw new HttpError(409,'Identificador reutilizado con otro contenido');
          const subs=recipientsFor(e.code,await store.subscriptions());
          const results=await Promise.all(subs.map(async s=> {
            const key=`gas:delivered:${e.id}:${s.id}`;
            if(await store.get(key)) return 'already';
            try {
              await push(s.subscription,{title:`GasGuard · ${eventNames[e.code]}`,body:e.code===3?'El sensor sigue detectando gas tras el cierre. Contacta al responsable.':`${eventNames[e.code]}. Consulta el monitor.`,tag:e.id,url:'/',urgent:e.code===3});
              await store.set(key,true); return 'accepted';
            } catch(err) {
              if(err.statusCode===404 || err.statusCode===410) { await store.remove(s.id); return 'expired'; }
              return 'failed';
            }
          }));
          const failed=results.filter(x=>x==='failed').length;
          await store.set(`gas:delivery:${e.id}`,{targets:subs.length,accepted:results.filter(x=>x==='accepted'||x==='already').length,failed});
          if(failed) throw new HttpError(503,'Push pendiente; se reintentará');
          return reply(200,{ok:true,targets:subs.length,acceptedByPushService:results.filter(x=>x==='accepted'||x==='already').length});
        } finally { await store.unlock(e.id,lease); }
      }
      throw new HttpError(404,'Ruta o método no disponible');
    } catch(e) { return res.status(e.status||503).json({error:e.status?e.message:'Servicio temporalmente no disponible; se reintentará.'}); }
  };
}
