const scope=self.registration.scope;
const prefix='climblink-calibration:'+scope+':';
const version=prefix+'3';
const page=scope;
const script=new URL('app.js',scope).href;
self.addEventListener('install',e=>e.waitUntil((async()=>{
  const cache=await caches.open(version);
  await cache.addAll([page,script].map(url=>new Request(url,{cache:'reload'})));
  await self.skipWaiting();
})()));
self.addEventListener('activate',e=>e.waitUntil((async()=>{
  for(const key of await caches.keys())if(key.startsWith(prefix)&&key!==version)await caches.delete(key);
  await self.clients.claim();
})()));
self.addEventListener('fetch',e=>{
  if(e.request.method!=='GET')return;
  const url=new URL(e.request.url);url.search='';url.hash='';
  const key=url.href===new URL('index.html',scope).href?page:url.href;
  if(key===page||key===script)e.respondWith(caches.open(version).then(async c=>(await c.match(key))||fetch(e.request)));
});
