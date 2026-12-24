// Démarrage : logiciel fermé puis rouvert aussitôt, fermeture en cours, compteur qui défile encore, page d'erreur réseau.
const fs=require('fs'),vm=require('vm'),assert=require('assert'),path=require('path');
const C='UC'+'a'.repeat(22),url=`https://studio.youtube.com/channel/${C}/analytics/x/explore?entity_type=CHANNEL&entity_id=${C}&explore_type=SUBSCRIBERS`;
const copy=v=>JSON.parse(JSON.stringify(v)),area=d=>({d,get:async()=>copy(d),set:async o=>{Object.assign(d,copy(o));}});
const local=area({known:{[C]:{url}}}),session=area({}),sent=[],created=[],reloaded=[],on={};let tabs=[],next=10,value='2200',readable=true,poll,links=0,cut=0;
const ev=n=>({addListener:f=>{on[n]=f;}});
const chrome={runtime:{id:'x',getURL:p=>'chrome-extension://x/'+p,getManifest:()=>({version:'2.20.0'}),connectNative:()=>(links++,{postMessage:m=>sent.push(m),disconnect(){cut++;},onMessage:ev('host'),onDisconnect:ev('end')}),onMessage:ev('message'),onStartup:ev(),onInstalled:ev(),reload(){}},
 storage:{local,session},alarms:{create(){},onAlarm:ev('alarm')},
 windows:{get:async id=>({id,type:'popup'}),getAll:async()=>[],create:async o=>{const id=next++,t={id:next++,windowId:id,url:decodeURIComponent(o.url.split('|')[1]),status:'complete',autoDiscardable:false};tabs.push(t);created.push(o);return{id,tabs:[t]};}},
 tabs:{query:async q=>tabs.filter(t=>!q.windowId||t.windowId===q.windowId),get:async id=>{const t=tabs.find(t=>t.id===id);if(!t)throw Error('absent');return t;},update:async()=>{},create:async()=>{throw Error('onglet interdit');},reload:async id=>reloaded.push(id),remove:async id=>{tabs=tabs.filter(t=>t.id!==id);on.removed(id);},getZoomSettings:async()=>({mode:'automatic',scope:'per-tab'}),setZoomSettings:async()=>{},onRemoved:ev('removed'),onUpdated:ev('updated'),onZoomChange:ev()},
 scripting:{executeScript:async o=>{if(!readable)throw Error('page erreur');return o.args?.length===2&&typeof o.args[0]==='boolean'?[{result:{r:{ok:true,value},hidden:false,data:0,ka:'ok'}}]:[{result:true}];}}};
vm.runInNewContext(fs.readFileSync(path.join(__dirname,'../background.js'),'utf8'),{chrome,navigator:{userAgent:''},URL,setTimeout,clearTimeout,setInterval:f=>{poll=f;},fetch:async()=>{throw 0},AbortController,console,Date,Promise,Map,Set});
const wait=ms=>new Promise(r=>setTimeout(r,ms)),ack=(state,t)=>on.host({type:'ack',state,embeds:t?[{channel:C,slot:0,token:t.repeat(32)}]:[]}),counts=()=>sent.filter(m=>m.type==='count').map(m=>m.count);
(async()=>{
 let n=0;const check=c=>{assert(c);n++;};await wait(20);
 let hellos=sent.length;on.host({type:'wake'});check(sent.length===hellos+1&&sent.at(-1).type==='hello');          // prévenue du démarrage
 value='22';ack('ok','a');await wait(60);check(created.length===1);                                                 // ouverte sans attendre le prochain tour
 value='2200';await poll();await wait(100);check(!counts().includes('22'));await wait(900);check(counts().length&&counts().every(c=>c==='2200')); // nombre partiel jamais envoyé
 ack('closing');chrome.tabs.remove(tabs[0].id);await wait(500);await poll();await wait(50);check(created.length===1);   // logiciel en fermeture : rien ne se rouvre
 check(cut===1);for(let k=0;k<4;k++){await poll();on.alarm({name:'sublycount-keepalive'});await wait(10);}check(links===1&&sent.length===(hellos=sent.length));                    // logiciel fermé : relais arrêté, aucun autre lancé
 on.updated(99,{url:'https://example.com/'},{id:99,url:'https://example.com/'});check(links===1);on.updated(98,{status:'loading',url},{id:98,windowId:97,url,status:'loading'});check(links===2);await wait(20);       // une page Studio la réveille
 ack('ok','b');await wait(60);check(created.length===2&&created[1].url.includes('b'.repeat(32)));                    // relancé une seconde après : réouverture immédiate
 readable=false;for(let k=0;k<5;k++){await poll();await wait(20);}check(reloaded.length===1);                       // page d'erreur : rechargée une fois, pas en boucle
 console.log(n+' startup assertions passed');process.exit(0);
})().catch(e=>{console.error(e);process.exit(1);});
