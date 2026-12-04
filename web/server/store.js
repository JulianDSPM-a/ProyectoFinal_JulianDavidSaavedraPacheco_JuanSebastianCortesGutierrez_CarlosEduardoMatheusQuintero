export class RedisStore {
  constructor(env=process.env) {
    if (env.UPSTASH_REDIS_REST_URL && env.UPSTASH_REDIS_REST_TOKEN) {
      this.url = env.UPSTASH_REDIS_REST_URL;
      this.token = env.UPSTASH_REDIS_REST_TOKEN;
    } else {
      this.url = env.KV_REST_API_URL;
      this.token = env.KV_REST_API_TOKEN;
    }
  }
  get configured() {
    return Boolean(this.url && this.token);
  }
  async command(...cmd) {
    if(!this.configured) throw Object.assign(new Error('Configura Redis en Vercel para conectar el detector.'),{status:503});
    const r=await fetch(this.url,{method:'POST',headers:{Authorization:`Bearer ${this.token}`,'Content-Type':'application/json'},body:JSON.stringify(cmd),signal:AbortSignal.timeout(6000)});
    if(!r.ok) throw new Error('Redis no disponible');
    const data=await r.json(); if(data.error) throw new Error('Error de almacenamiento'); return data.result;
  }
  async get(key) { const v=await this.command('GET',key); return v===null?null:JSON.parse(v); }
  async set(key,value,ttl=604800) { return this.command('SET',key,JSON.stringify(value),'EX',ttl); }
  async subscriptions() { const values=await this.command('HVALS','gas:subscriptions'); return values.map(JSON.parse); }
  async subscribe(id,value) {
    return this.command('EVAL',"if redis.call('HEXISTS',KEYS[1],ARGV[1])==0 and redis.call('HLEN',KEYS[1])>=20 then return 0 end redis.call('HSET',KEYS[1],ARGV[1],ARGV[2]) return 1",1,'gas:subscriptions',id,JSON.stringify(value));
  }
  async remove(id) { return this.command('HDEL','gas:subscriptions',id); }
  async history() { return (await this.command('LRANGE','gas:history',0,49)).map(JSON.parse); }
  async record(e) {
    return this.command('EVAL',"local old=redis.call('GET',KEYS[1]); if old then return old end redis.call('SET',KEYS[1],ARGV[1],'EX',604800); redis.call('LPUSH',KEYS[2],ARGV[1]); redis.call('LTRIM',KEYS[2],0,49); return ARGV[1]",2,`gas:event:${e.id}`,'gas:history',JSON.stringify(e));
  }
  async lock(id,token) { return this.command('SET',`gas:lock:${id}`,token,'NX','EX',30); }
  async unlock(id,token) { return this.command('EVAL',"if redis.call('GET',KEYS[1])==ARGV[1] then return redis.call('DEL',KEYS[1]) else return 0 end",1,`gas:lock:${id}`,token); }
  async rate(key,limit,seconds) {
    const count=await this.command('EVAL',"local n=redis.call('INCR',KEYS[1]); if n==1 then redis.call('EXPIRE',KEYS[1],ARGV[1]) end return n",1,`gas:rate:${key}`,seconds);
    return count<=limit;
  }
}
