import webpush from 'web-push';
import { randomBytes } from 'node:crypto';
import { writeFileSync, existsSync } from 'node:fs';
const target='.env.local';
if(existsSync(target)) throw new Error('.env.local ya existe. No se sobrescribirá.');
const keys=webpush.generateVAPIDKeys();
const secret=()=>randomBytes(32).toString('hex');
writeFileSync(target,`DEVICE_ID=zybo-gas-01\nDEVICE_TOKEN=${secret()}\nDASHBOARD_TOKEN=${secret()}\nCONTACT_TOKEN=${secret()}\nVAPID_PUBLIC_KEY=${keys.publicKey}\nVAPID_PRIVATE_KEY=${keys.privateKey}\nVAPID_SUBJECT=mailto:CAMBIA_TU_CORREO@example.com\nUPSTASH_REDIS_REST_URL=\nUPSTASH_REDIS_REST_TOKEN=\n`,{mode:0o600});
console.log('Claves guardadas en .env.local (ignorado por Git). Completa correo y Redis. No compartas este archivo.');
