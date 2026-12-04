export class HttpError extends Error { constructor(status, message) { super(message); this.status=status; } }
export const eventNames = { 1:'Dispositivo iniciado', 2:'Gas detectado · válvula cerrada', 3:'Urgente · el gas persiste', 4:'Gas despejado · pendiente de revisión', 5:'Válvula habilitada localmente', 6:'Alerta cancelada por el control local' };
export function validateFrame(x, event=false) {
  if (!x || typeof x !== 'object') throw new HttpError(400,'Falta la lectura');
  for (const [k,min,max] of [['seq',0,4294967295],['uptimeMs',0,4294967295],['level',0,100],['state',0,4],['countdown',0,255],['dropped',0,255]]) {
    if (!Number.isInteger(x[k]) || x[k]<min || x[k]>max) throw new HttpError(400,`Lectura inválida: ${k}`);
  }
  for (const k of ['gas','presence','recentPresence','valveClosed','rearmReady']) if (typeof x[k]!=='boolean') throw new HttpError(400,`Lectura inválida: ${k}`);
  const result=Object.fromEntries(['seq','uptimeMs','level','state','countdown','dropped','gas','presence','recentPresence','valveClosed','rearmReady'].map(k=>[k,x[k]]));
  if(event) {
    if(!eventNames[x.code] || !Number.isInteger(x.code)) throw new HttpError(400,'Evento desconocido');
    if(typeof x.id!=='string' || !/^[a-zA-Z0-9_-]{8,90}$/.test(x.id)) throw new HttpError(400,'Identificador inválido');
    result.code=x.code; result.id=x.id;
  }
  return result;
}
export function validateSubscription(x) {
  const s=x?.subscription;
  let u; try { u=new URL(s.endpoint); } catch { throw new HttpError(400,'Suscripción inválida'); }
  const host=u.hostname;
  const allowed=host==='fcm.googleapis.com' || host==='updates.push.services.mozilla.com' || host==='web.push.apple.com' || host.endsWith('.push.apple.com') || host.endsWith('.notify.windows.com');
  if(u.protocol!=='https:' || u.port || u.username || u.password || !allowed || s.endpoint.length>2048) throw new HttpError(400,'Proveedor push no permitido');
  if(!/^[A-Za-z0-9_-]{87}$/.test(s.keys?.p256dh||'') || !/^[A-Za-z0-9_-]{22}$/.test(s.keys?.auth||'')) throw new HttpError(400,'Claves push inválidas');
  const name=String(x.name||'').trim();
  if(name.length<1 || name.length>60) throw new HttpError(400,'Escribe un nombre de 1 a 60 caracteres');
  return { name, subscription:{endpoint:s.endpoint,keys:{p256dh:s.keys.p256dh,auth:s.keys.auth}} };
}
export function recipientsFor(code, subscriptions) { return subscriptions.filter(s=>code===3 || s.role==='primary'); }
