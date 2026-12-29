// Fonctionnement calme : contrôle toutes les 3 secondes, confirmation rapide d'un nouveau nombre, session Google, internet, veille, rechargements.
const fs=require('fs'),vm=require('vm'),assert=require('assert'),path=require('path');
const C='UC'+'a'.repeat(22),url=`https://studio.youtube.com/channel/${C}/analytics/x/explore?entity_type=CHANNEL&entity_id=${C}&explore_type=SUBSCRIBERS`,token='a'.repeat(32);
const copy=v=>JSON.parse(JSON.stringify(v)),area=(d,w)=>({d,get:async()=>copy(d),set:async o=>{w&&o.ui&&w.push(1);Object.assign(d,copy(o));}});
const writes=[],local=area({known:{[C]:{url}},counts:{[C]:'2200'}},writes),session=area({docked:{[C+':0']:{tabId:5,windowId:4}}}),sent=[],reloaded=[],on={},timers=[];let value='2200',data=0,hidden=false,clock=1e12,beat,scans=0;
const tab={id:5,windowId:4,url,status:'complete',autoDiscardable:false},nav={userAgent:'',onLine:true},ev=n=>({addListener:f=>{on[n]=f;}});
const chrome={runtime:{id:'x',getURL:p=>'chrome-extension://x/'+p,getManifest:()=>({version:'2.22.0'}),connectNative:()=>({postMessage:m=>sent.push(m),disconnect(){},onMessage:ev('host'),onDisconnect:ev('end')}),onMessage:ev('message'),onStartup:ev(),onInstalled:ev(),reload(){}},
 storage:{local,session},alarms:{create(){},onAlarm:ev()},windows:{get:async id=>({id,type:'popup'}),getAll:async()=>[],create:async()=>{throw Error('fenêtre interdite');}},
 tabs:{query:async()=>tab.url&&tab.url.startsWith('https://studio')?[tab]:[],get:async()=>tab,update:async()=>{},create:async()=>{throw Error('onglet interdit');},reload:async id=>reloaded.push(id),remove:async()=>{},getZoomSettings:async()=>({mode:'automatic',scope:'per-tab'}),setZoomSettings:async()=>{},onRemoved:ev('removed'),onUpdated:ev('updated'),onZoomChange:ev()},
 scripting:{executeScript:async o=>{if(o.args?.length===2&&typeof o.args[0]==='boolean'){scans+=o.args[0];return [{result:{r:{ok:true,value},hidden,data,ka:'ok'}}];}return [{result:true}];}}};
class D extends Date{static now(){return clock;}}
const ctx={chrome,navigator:nav,URL,setTimeout,clearTimeout,setInterval:f=>{beat=f;},fetch:async()=>{throw 0},AbortController,console,Date:D,Promise,Map,Set,addEventListener:(n,f)=>{on[n]=f;}};
vm.runInNewContext(fs.readFileSync(path.join(__dirname,'../background.js'),'utf8'),ctx);
const wait=ms=>new Promise(r=>setTimeout(r,ms)),count=()=>sent.filter(m=>m.type==='count').length,ok=()=>on.host({type:'ack',state:'ok',embeds:[{channel:C,slot:0,token}]});
const run=async s=>{for(let k=0;k<s;k++){clock+=1000;await beat();ok();await wait(6);}};
(async()=>{
 let n=0;const check=c=>{assert(c);n++;};await wait(20);ok();await run(6);check(count()>0);
 let c=count(),w=writes.length;scans=0;await run(60);const per=(count()-c)/60;if(process.env.V)console.log(per,writes.length-w,scans);check(per>.28&&per<.4);                 // une lecture toutes les 3 s
 check(writes.length-w<=8);check(scans<=5);                                                                          // presque aucune écriture, la page n'est pas reparcourue à chaque fois
 // Fenêtre de l'extension : évolution du jour et versions données par le logiciel. Un vieux logiciel ne la donne pas : rien d'inventé.
 const vu=()=>local.d.ui.channels.find(x=>x.channel===C);on.host({type:'ack',state:'ok',app:'1.51.0',channel:C,slot:0,day:9});await wait(20);check(vu().day===9&&vu().slot===0&&local.d.ui.app==='1.51.0');
 on.host({type:'ack',state:'ok',channel:C,slot:0});await wait(20);check(vu().day===undefined);
 value='2201';c=count();on.message({type:'counter-changed'},{id:'x',tab},()=>{});await wait(30);check(count()===c+1);await wait(400);check(count()===c+2&&sent.filter(m=>m.type==='count').at(-1).count==='2201'); // envoyé tout de suite, confirmé 0,3 s après
 // Page cachée : les données de YouTube arrivent, aucun rechargement. Elles s'arrêtent : vérification.
 hidden=true;for(let k=0;k<100;k++){data=clock;await run(3);}check(reloaded.length===0);
 await run(240);check(reloaded.length>=1);const r=reloaded.length;hidden=false;await run(3);
 // Internet coupé puis revenu : annoncé, pages rechargées une fois.
 nav.onLine=false;on.offline();check(sent.at(-1).type==='hello'&&sent.at(-1).online===false);await run(3);check(sent.at(-1).online===false);
 nav.onLine=true;clock+=20000;on.online();check(sent.at(-1).online===true);await wait(1600);check(reloaded.length===r+1);
 // Sortie de veille : dix minutes sans battement.
 clock+=600000;await beat();await wait(3100);check(reloaded.length===r+2);
 // Google demande de se reconnecter dans la page intégrée.
 tab.url=undefined;await run(12);check(sent.some(m=>m.type==='signin'&&m.channel===C));tab.url=url;await run(8);c=count();await run(6);check(count()>c);
 console.log(n+' calm / network / sleep assertions passed');process.exit(0);
})().catch(e=>{console.error(e);process.exit(1);});
