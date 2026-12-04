import React, { useEffect, useState } from 'react';
import { createRoot } from 'react-dom/client';
import './style.css';
const names=['Espera de habilitación','Vigilancia','Alerta con presencia','Cierre por gas','Revisión pendiente'];
const events={1:'Dispositivo iniciado',2:'Cierre automático de la válvula',3:'Gas persistente después del cierre',4:'Gas despejado. Revisión pendiente',5:'Válvula habilitada desde el botón físico',6:'Alerta cancelada por el control local'};
const sections = {
 Monitor: {icon: 'grid', title: 'Monitor del detector'},
 Eventos: {icon: 'clock', title: 'Historial de eventos'},
 Contactos: {icon: 'users', title: 'Contactos de alerta'},
};
const demoTail={normal:[12,11,12,13,12],leak:[24,39,52,60,64],urgent:[24,39,52,64,75,78],closed:[29,58,69,36,12]};
const demoCodes={normal:[5,1],leak:[5,1],urgent:[3,2,1],closed:[4,2,1]};
function Icon({name,size=20}) {
 const paths={shield:'M12 3 4 6v6c0 4 8 9 8 9s8-5 8-9V6l-8-3Z',grid:'M3 3h7v7H3z M14 3h7v7h-7z M3 14h7v7H3z M14 14h7v7h-7z',bell:'M6 8a6 6 0 0 1 12 0c0 7 3 7 3 9H3c0-2 3-2 3-9 M9 21h6',users:'M16 21v-3a4 4 0 0 0-4-4H6a4 4 0 0 0-4 4v3 M9 3a4 4 0 1 0 0 8 4 4 0 0 0 0-8 M17 4a4 4 0 0 1 0 8 M19 15a4 4 0 0 1 3 4v2',pulse:'M2 12h5l3-7 4 14 3-7h5',check:'m5 12 4 4L19 6',wifi:'M3 8a15 15 0 0 1 18 0 M6 12a10 10 0 0 1 12 0 M9 16a5 5 0 0 1 6 0 M12 20h.01',valve:'M3 10h18v7H3z M12 10V5 M7 5h10',clock:'M12 3a9 9 0 1 0 0 18 9 9 0 0 0 0-18 M12 7v5l3 2',info:'M12 3a9 9 0 1 0 0 18 9 9 0 0 0 0-18 M12 11v6 M12 7h.01',logout:'M9 3H4v18h5 M10 12h11 M17 8l4 4-4 4'};
 return <svg width={size} height={size} viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="1.65" strokeLinecap="round" strokeLinejoin="round" aria-hidden="true"><path d={paths[name]||paths.info}/></svg>;
}
function makeDemo(scenario) {
 const urgent=scenario==='urgent', leak=scenario==='leak', closed=urgent||scenario==='closed';
 return {gas:urgent||leak,presence:leak,recentPresence:leak,valveClosed:closed,rearmReady:scenario==='closed',level:urgent?78:leak?64:12,state:urgent?3:leak?2:closed?4:1,countdown:leak?15:0,fpgaOnline:true,receivedAt:new Date().toISOString(),uptimeMs:284000,dropped:0};
}
export function App() {
 const [token,setToken]=useState(()=>sessionStorage.getItem('gas-token')||'');
 const [tab,setTab]=useState('Monitor'),[mode,setMode]=useState(()=>token?'live':'demo'),[scenario,setScenario]=useState('normal');
 const [config,setConfig]=useState({}),[live,setLive]=useState(null),[history,setHistory]=useState([]),[contacts,setContacts]=useState([]);
 const [key,setKey]=useState(''),[name,setName]=useState(()=>localStorage.getItem('gas-name')||'');
 const [modal,setModal]=useState(false),[notice,setNotice]=useState(''),[busy,setBusy]=useState(false),[error,setError]=useState(''),[now,setNow]=useState(Date.now());
 const [samples,setSamples]=useState([]),[subscribed,setSubscribed]=useState(false);
 async function api(path,method='GET',body,auth=token) {
  const r=await fetch(`/api/${path}`,{method,headers:{'Content-Type':'application/json',Authorization:`Bearer ${auth}`},body:body?JSON.stringify(body):undefined});
  if(r.status>=500) throw new Error('El servicio del detector no está disponible por ahora.');
  const d=await r.json(); if(!r.ok) throw new Error(d.error||'No fue posible conectar'); return d;
 }
 useEffect(()=>{fetch('/api/config').then(r=>r.json()).then(setConfig).catch(()=>setConfig({}));if('serviceWorker' in navigator) navigator.serviceWorker.register('/sw.js').then(r=>r.pushManager?.getSubscription()).then(s=>setSubscribed(Boolean(s))).catch(()=>{});},[]);
 useEffect(()=>{const id=setInterval(()=>setNow(Date.now()),1000);return()=>clearInterval(id);},[]);
 useEffect(()=>{
  if(mode!=='live'||!token)return; let active=true;
  async function poll(){try {const d=await api('status');if(!active)return;setLive(d.status);setHistory(d.events);setContacts(d.contacts);setError('');if(d.status)setSamples(prev=>prev.at(-1)?.receivedAt===d.status.receivedAt?prev:[...prev,d.status].slice(-60));}catch(e){if(active)setError(e.message);}}
  poll();const id=setInterval(poll,5000);return()=>{active=false;clearInterval(id);};
 },[mode,token]);
 const demo=mode==='demo',data=demo?makeDemo(scenario):live;
 const online=demo||Boolean(data?.fpgaOnline&&now-Date.parse(data.receivedAt)<45000&&!error);
 const lastReading = live?.receivedAt;
 const alarming=online&&data?.gas;
 const title=!data?'Esperando al detector':!online?'Sin datos recientes':alarming
  ? (data.valveClosed?'Gas persistente después del cierre':'Se detecta presencia de gas')
  : (data.state===0?'En espera de habilitación':data.valveClosed?'Gas despejado, revisión pendiente':'El sensor no detecta gas');
 const description=online && data.state===0?'La válvula se habilita desde el botón físico.'
  : online && !alarming && data.valveClosed?'El rearme se realiza desde el botón físico.':null;
 const plot=demo?[12,13,12,14,12,11,13,12,12,11,12,13,11,12,12,13,12,12,11,12,12,13,12,12,13,12,12,13,12,12,...demoTail[scenario]]:samples.filter(s=>s.fpgaOnline).map(s=>s.level);
 const list=demo?demoCodes[scenario].map((code,i)=>({id:`demo-${code}`,code,receivedAt:new Date(now-i*60000).toISOString()})):history;
 async function act(fn){setBusy(true);setNotice('');try{await fn();}catch(e){setNotice(e.message);}finally{setBusy(false);}}
 async function connect(e){e.preventDefault();await act(async()=>{const d=await api('status','GET',undefined,key);sessionStorage.setItem('gas-token',key);setToken(key);setLive(d.status);setMode('live');setModal(false);setKey('');});}
 function signOut() {
  sessionStorage.removeItem('gas-token');
  setToken('');
  setMode('demo');
  setLive(null);
  setHistory([]);
  setContacts([]);
  setSamples([]);
  setNotice('');
  setError('');
 }
 async function subscribe(){await act(async()=>{
  if(!name.trim())throw new Error('Escribe tu nombre para identificar este navegador.');
  if(!('serviceWorker' in navigator)||!('PushManager' in window)||!('Notification' in window))throw new Error('Los avisos no están disponibles en este navegador. En iPhone, abre GasGuard desde la pantalla de inicio.');
  if(!config.publicKey)throw new Error('Las notificaciones no están disponibles por ahora.');
  if(await Notification.requestPermission()!=='granted')throw new Error('Permite las notificaciones en los ajustes de este sitio.');
  const registration=await navigator.serviceWorker.ready;
  const b64=config.publicKey.replace(/-/g,'+').replace(/_/g,'/');
  const applicationServerKey=Uint8Array.from(atob(b64+'='.repeat((4-b64.length%4)%4)),c=>c.charCodeAt(0));
  const subscription=await registration.pushManager.getSubscription()||await registration.pushManager.subscribe({userVisibleOnly:true,applicationServerKey});
  await api('subscriptions','POST',{name,subscription:subscription.toJSON()});localStorage.setItem('gas-name',name);setSubscribed(true);setNotice('Notificaciones activadas para este navegador.');
 });}
 async function testPush(){await act(async()=>{const s=await (await navigator.serviceWorker.ready).pushManager.getSubscription();await api('test','POST',{endpoint:s?.endpoint});setNotice('Comprueba que el aviso de prueba aparezca en este dispositivo.');});}
 async function unsubscribe(){await act(async()=>{const s=await (await navigator.serviceWorker.ready).pushManager.getSubscription();if(s){await api('subscriptions','DELETE',{endpoint:s.endpoint});await s.unsubscribe();}setSubscribed(false);setNotice('Notificaciones desactivadas en este navegador.');});}
 const notificationPanel = (
  <section className="card subscribe">
   <div className="iconbox"><Icon name="bell"/></div>
   <h2>Avisos en este navegador</h2>
   {subscribed ? (
    <div className="buttonrow">
     <button onClick={testPush} disabled={busy}>Enviar prueba</button>
     <button onClick={unsubscribe} disabled={busy}>Desactivar</button>
    </div>
   ) : (
    <>
     <label htmlFor="person">Nombre del contacto</label>
     <input id="person" value={name} onChange={e=>setName(e.target.value)} maxLength={60}/>
     <button className="primary" disabled={busy} onClick={subscribe}><Icon name="bell"/>Activar avisos</button>
    </>
   )}
  </section>
 );

 const points = plot.length>1?plot.map((level,i)=>[i*700/(plot.length-1),190-level*1.9].join(',')).join(' '):'';

 return (
  <div className="app">
   <aside className="sidebar">
    <a className="brand" href="/" aria-label="GasGuard inicio"><span><Icon name="shield" size={26}/></span>gasguard<span className="brand-dot">.</span></a>
    <nav aria-label="Secciones">
     {Object.entries(sections).map(([label,{icon}])=>(
      <button key={label} className={tab===label?'active':''} aria-current={tab===label?'page':undefined} onClick={()=>setTab(label)}>
       <Icon name={icon}/>{label}
      </button>
     ))}
    </nav>
    <div className="sidebar-bottom">
     <div className="device-mark"><Icon name="pulse"/><div><strong>Zybo Z7 + ESP32</strong><span>Prototipo académico</span></div></div>
    </div>
   </aside>

   <div className="main"><main>
    <div className="page-title">
     <h1>{sections[tab].title}</h1>
     {token && <button className="connect" onClick={signOut}><Icon name="logout"/>Cerrar sesión</button>}
     {!token && <button className="connect" onClick={()=>setModal(true)}><Icon name="wifi"/>Conectar detector</button>}
    </div>

    <div className="demo-bar">
     <div>
      <span className="demo-tag">{demo?'DEMO':'EN VIVO'}</span>
      {demo ? <span>Datos de ejemplo</span> : (
       <span>
        {!online && 'Sin datos recientes'}
        {!online && lastReading && ' · '}
        {lastReading && <>Última lectura <time dateTime={lastReading}>{new Date(lastReading).toLocaleTimeString('es-CO')}</time></>}
       </span>
      )}
     </div>
     {demo ? (
      <select aria-label="Escenario de demostración" value={scenario} onChange={e=>setScenario(e.target.value)}>
       <option value="normal">Vigilancia normal</option>
       <option value="leak">Gas con presencia</option>
       <option value="urgent">Gas persistente · urgente</option>
       <option value="closed">Gas despejado · válvula cerrada</option>
      </select>
     ) : <button onClick={()=>setMode('demo')}>Ver demostración</button>}
     {demo && token && <button onClick={()=>setMode('live')}>Volver al detector</button>}
    </div>

    {!demo && error && <div className="notice error" role="alert">{error}</div>}
    {!modal && notice && <div className="notice" role="status">{notice}<button aria-label="Cerrar aviso" onClick={()=>setNotice('')}>×</button></div>}

    {tab==='Monitor' && (
     <>
      <section className={'status-banner '+(alarming?'danger':!online?'offline':'')}>
       <div className="status-symbol"><Icon name={alarming?'bell':online?'shield':'wifi'} size={32}/></div>
       <div><h2>{title}</h2>{description && <p>{description}</p>}</div>
       {online && <span className="pill">{names[data.state]}</span>}
      </section>

      <div className="metrics">
       <section className="card metric">
        <div className="metric-heading">Nivel del sensor MQ-2<Icon name="pulse"/></div>
        <div className="metric-value">{online?data.level:'—'}{online && <span>%</span>}</div>
        <div className="meter"><i style={{width:(online?data.level:0)+'%',background:alarming?'#b54935':undefined}}/></div>
        <small>Escala relativa del sensor</small>
       </section>
       <section className="card metric">
        <div className="metric-heading">Válvula<Icon name="valve"/></div>
        <div className="metric-value text-value">{online?(data.valveClosed?'Cerrada':'Abierta'):'Sin datos'}</div>
        <small>Posición ordenada por el detector</small>
       </section>
       <section className="card metric">
        <div className="metric-heading">Movimiento reciente<Icon name="users"/></div>
        <div className="metric-value text-value">{online?(data.recentPresence?'Detectado':'Sin detección'):'Sin datos'}</div>
        <small>{online && data.countdown?'Cierre en '+data.countdown+' s':'Últimos 30 segundos'}</small>
       </section>
      </div>

      <section className="card chart">
       <h2>Actividad del sensor</h2>
       <div className="plot">
        <div className="axis"><span>100%</span><span>75%</span><span>50%</span><span>25%</span><span>0%</span></div>
        <svg viewBox="0 0 700 190" preserveAspectRatio="none" role="img" aria-label={demo?'Gráfica de datos de ejemplo':'Gráfica de lecturas recibidas'}>
         <defs><linearGradient id="fill" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stopColor="#478d77" stopOpacity=".18"/><stop offset="1" stopColor="#478d77" stopOpacity=".01"/></linearGradient></defs>
         {[0,47.5,95,142.5,189].map(y=><line key={y} x1="0" x2="700" y1={y} y2={y} stroke="#e5ece9" strokeDasharray="8 4"/>)}
         {plot.length>1 && <>
          <polygon points={'0,190 '+points+' 700,190'} fill="url(#fill)"/>
          <polyline points={points} fill="none" stroke={alarming?'#b54935':'#3b8069'} strokeWidth="2.5" vectorEffect="non-scaling-stroke"/>
         </>}
        </svg>
       </div>
       <div className="plot-bottom"><span>Lecturas anteriores</span><span>Última lectura</span></div>
      </section>
     </>
    )}

    {(tab==='Monitor'||tab==='Eventos') && (
     <section className="card event-card" aria-label={tab==='Monitor'?'Eventos recientes':'Historial de eventos'}>
      {tab==='Monitor' && <div className="section-title"><h2>Eventos recientes</h2><button className="text-button" onClick={()=>setTab('Eventos')}>Ver todos</button></div>}
      {list.length ? (
       <div className="table-wrap">
        <table>
         <thead><tr><th scope="col">Evento</th><th scope="col">Prioridad</th><th scope="col">Hora</th><th scope="col">Destinatarios</th></tr></thead>
         <tbody>
          {list.slice(0,tab==='Monitor'?3:50).map(e=>(
           <tr key={e.id}>
            <td><span className={'event-icon '+(e.code===3?'red':'')}><Icon name={e.code===3?'bell':'check'} size={17}/></span>{events[e.code]}</td>
            <td><span className={'severity '+(e.code===3?'urgent':'')}>{e.code===3?'Urgente':e.code===2?'Alerta':'Información'}</span></td>
            <td>{new Date(e.receivedAt).toLocaleTimeString('es-CO',{hour:'2-digit',minute:'2-digit'})}</td>
            <td>{e.code===3?'Responsable + apoyo':'Responsable'}</td>
           </tr>
          ))}
         </tbody>
        </table>
       </div>
      ) : <p className="empty">Todavía no hay eventos registrados.</p>}
     </section>
    )}

    {tab==='Contactos' && (
     <div className={demo?undefined:'content-grid'}>
      <section className="card contacts">
       <h2>{demo?'Quién recibe los avisos':'Contactos registrados'}</h2>
       <p>El responsable recibe todos los avisos. Los contactos de apoyo reciben las alertas urgentes.</p>
       {!demo && (contacts.length ? contacts.map(c=>(
        <div className="person" key={c.id}>
         <span className="avatar" aria-hidden="true">{c.name.slice(0,2).toUpperCase()}</span>
         <div><strong>{c.name}</strong><p>{c.role==='primary'?'Responsable':'Apoyo'}</p></div>
        </div>
       )) : <p className="empty">Aún no hay contactos registrados.</p>)}
      </section>
      {!demo && notificationPanel}
     </div>
    )}

    {modal && (
     <div className="modal-backdrop" onClick={()=>{setModal(false);setNotice('');}}>
      <section className="modal card" role="dialog" aria-modal="true" aria-labelledby="login-title" onClick={e=>e.stopPropagation()}>
       <button className="close" aria-label="Cerrar" onClick={()=>{setModal(false);setNotice('');}}>×</button>
       <h2 id="login-title">Conectar detector</h2>
       <form onSubmit={connect}>
        <label htmlFor="access">Clave de acceso</label>
        <input id="access" type="password" autoFocus autoComplete="current-password" value={key} onChange={e=>setKey(e.target.value)} required/>
        <button className="primary" disabled={busy} type="submit">{busy?'Conectando…':'Abrir monitor'}</button>
       </form>
       {notice && <p role="alert">{notice}</p>}
      </section>
     </div>
    )}
   </main></div>
  </div>
 );
}
if(document.getElementById('root')) createRoot(document.getElementById('root')).render(<App/>);
