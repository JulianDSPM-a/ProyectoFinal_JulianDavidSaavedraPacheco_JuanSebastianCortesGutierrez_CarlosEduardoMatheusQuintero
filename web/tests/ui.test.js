// DOM tests run in Node, without opening or controlling a browser.
import test from 'node:test';
import assert from 'node:assert/strict';
import { JSDOM } from 'jsdom';
import { build } from 'esbuild';
import React, { act } from 'react';
import { pathToFileURL } from 'node:url';
import { resolve } from 'node:path';
await build({entryPoints:['src/main.jsx'],outfile:'node_modules/.cache/gasguard-ui-test.mjs',bundle:true,platform:'node',format:'esm',external:['react','react-dom/client'],plugins:[{name:'ignore-css',setup(b){b.onLoad({filter:/\.css$/},()=>({contents:'',loader:'js'}));}}]});
const dom=new JSDOM('<html><body><div id="test-root"></div></body></html>',{url:'http://localhost/'});
Object.assign(globalThis,{window:dom.window,document:dom.window.document,sessionStorage:dom.window.sessionStorage,localStorage:dom.window.localStorage,IS_REACT_ACT_ENVIRONMENT:true});
Object.defineProperty(globalThis,'navigator',{value:dom.window.navigator,configurable:true});
let statusAvailable=false;
let reading={fpgaOnline:true,receivedAt:new Date(Date.now()-15000).toISOString(),gas:false,valveClosed:false,recentPresence:false,level:12,state:1,countdown:0};
globalThis.fetch=async (url,options)=>{
 if(url==='/api/config') return {ok:true,json:async()=>({configured:false})};
 assert.equal(url,'/api/status');
 assert.equal(options.headers.Authorization,'Bearer clave-de-prueba');
 if(!statusAvailable) return {ok:false,status:503,json:async()=>({error:'Configura Redis en Vercel'})};
 return {ok:true,json:async()=>({
  status:reading,
  events:[],
  contacts:[{id:'contact-1',name:'Contacto de prueba',role:'contact'}],
 })};
};
const {createRoot}=await import('react-dom/client');
const {App}=await import(pathToFileURL(resolve('node_modules/.cache/gasguard-ui-test.mjs')));
test('the presentation restores the live session and refreshes the three readings',async t=>{
 const root=createRoot(document.getElementById('test-root'));
 await act(async()=>root.render(React.createElement(App)));
 const text=()=>document.body.textContent;
 assert.match(text(),/El sensor no detecta gas/);
 assert.match(text(),/DEMO/);
 const select=document.querySelector('select');
 await act(async()=>{select.value='urgent';select.dispatchEvent(new window.Event('change',{bubbles:true}));});
 assert.match(text(),/Gas persistente después del cierre/);
 assert.match(text(),/Responsable \+ apoyo/);
 await act(async()=>{select.value='leak';select.dispatchEvent(new window.Event('change',{bubbles:true}));});
 assert.match(text(),/Se detecta presencia de gas/);
 assert.doesNotMatch(text(),/Cierre automático de la válvula/);
 await act(async()=>{select.value='closed';select.dispatchEvent(new window.Event('change',{bubbles:true}));});
 assert.match(text(),/Gas despejado, revisión pendiente/);
 const button=label=>Array.from(document.querySelectorAll('button')).find(b=>b.textContent===label);
 assert.deepEqual(Array.from(document.querySelectorAll('nav button'),b=>b.textContent),['Monitor','Eventos','Contactos']);
 await act(async()=>button('Ver todos').click());
 assert.match(text(),/Historial de eventos/);
 await act(async()=>button('Contactos').click());
 assert.match(text(),/Los contactos de apoyo reciben las alertas urgentes/);
 await act(async()=>button('Conectar detector').click());
 assert.equal(document.querySelector('[role="dialog"]').getAttribute('aria-modal'),'true');
 const access=document.querySelector('#access');
 assert.equal(access.type,'password');
 assert.doesNotMatch(text(),/Vercel|Redis|VAPID|cableado/i);
 const setValue=Object.getOwnPropertyDescriptor(window.HTMLInputElement.prototype,'value').set;
 await act(async()=>{setValue.call(access,'clave-de-prueba');access.dispatchEvent(new window.Event('input',{bubbles:true}));});
 await act(async()=>button('Abrir monitor').click());
 assert.match(text(),/El servicio del detector no está disponible/);
 assert.doesNotMatch(text(),/Vercel|Redis/);
 statusAvailable=true;
 await act(async()=>button('Abrir monitor').click());
 assert.equal(document.querySelector('[role="dialog"]'),null);
 assert.match(text(),/EN VIVO/);
 assert.match(text(),/Contacto de prueba/);

 await act(async()=>root.unmount());
 t.mock.timers.enable({apis:['setInterval']});
 const reopened=createRoot(document.getElementById('test-root'));
 await act(async()=>reopened.render(React.createElement(App)));
 assert.match(text(),/EN VIVO/);
 assert.doesNotMatch(text(),/Datos de ejemplo/);
 const metrics=()=>Array.from(document.querySelectorAll('.metric-value'),node=>node.textContent);
 assert.deepEqual(metrics(),['12%','Abierta','Sin detección']);
 assert.equal(document.querySelector('time').dateTime,reading.receivedAt);

 reading={...reading,receivedAt:new Date().toISOString(),gas:true,valveClosed:true,recentPresence:true,level:64,state:3};
 await act(async()=>t.mock.timers.tick(5000));
 assert.deepEqual(metrics(),['64%','Cerrada','Detectado']);
 assert.equal(document.querySelector('time').dateTime,reading.receivedAt);

 await act(async()=>button('Cerrar sesión').click());
 assert.equal(sessionStorage.getItem('gas-token'),null);
 assert.match(text(),/DEMO/);
 assert.doesNotMatch(text(),/Contacto de prueba/);
 await act(async()=>reopened.unmount());dom.window.close();
});
