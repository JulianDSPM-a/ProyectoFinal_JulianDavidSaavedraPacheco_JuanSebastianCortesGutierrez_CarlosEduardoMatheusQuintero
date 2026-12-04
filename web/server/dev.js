import http from 'node:http';
import { createServer } from 'vite';
import { makeApp } from './app.js';
const vite=await createServer({server:{middlewareMode:true},appType:'spa'});
const app=makeApp();
http.createServer(async(req,res)=> {
  if(!req.url.startsWith('/api/')) return vite.middlewares(req,res);
  let raw='';
  for await(const chunk of req) { raw+=chunk; if(raw.length>16384) {res.writeHead(413);res.end();return;} }
  req.body=raw||undefined;
  res.status=code=>{res.statusCode=code;return res;};
  res.json=data=>{res.setHeader('Content-Type','application/json');res.end(JSON.stringify(data));};
  await app(req,res);
}).listen(5173,'127.0.0.1',()=>console.log('GasGuard: http://127.0.0.1:5173'));
