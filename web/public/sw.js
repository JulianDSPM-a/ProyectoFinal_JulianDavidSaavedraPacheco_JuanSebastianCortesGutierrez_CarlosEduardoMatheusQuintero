self.addEventListener('push',event=>{
 let data;try{data=event.data.json();}catch{data={title:'GasGuard',body:'Hay un nuevo aviso del detector.'};}
 event.waitUntil(self.registration.showNotification(data.title||'GasGuard',{body:data.body,icon:'/icon-192.png',badge:'/icon-192.png',tag:data.tag,renotify:true,requireInteraction:Boolean(data.urgent),data:{url:'/'}}));
});
self.addEventListener('notificationclick',event=>{
 event.notification.close();event.waitUntil((async()=>{const tabs=await clients.matchAll({type:'window',includeUncontrolled:true});for(const tab of tabs){if(new URL(tab.url).origin===self.location.origin){await tab.focus();return;}}await clients.openWindow('/');})());
});
