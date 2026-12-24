// Déconnexion dans le logiciel : l'extension oublie la chaîne, puis relit dès la reconnexion.
const fs=require('fs'),vm=require('vm'),path=require('path'),assert=require('assert');
const C='UC'+'a'.repeat(22),url=`https://studio.youtube.com/channel/${C}/analytics/x/explore?entity_type=CHANNEL&entity_id=${C}&explore_type=SUBSCRIBERS`;
const area=()=>{const d={};return{d,get:async()=>JSON.parse(JSON.stringify(d)),set:async o=>{Object.assign(d,JSON.parse(JSON.stringify(o)));}}};
const local=area(),session=area(),sent=[],ev=()=>({addListener(){}});let onMessage,value='2200';
const tab={id:1,windowId:1,url,status:'complete',autoDiscardable:false};
const chrome={runtime:{id:'x',getURL:p=>'chrome-extension://x/'+p,getManifest:()=>({version:'2.20.0'}),connectNative:()=>({postMessage:m=>sent.push(m),onMessage:{addListener:f=>onMessage=f},onDisconnect:ev()}),onMessage:ev(),onStartup:ev(),onInstalled:ev(),reload(){}},
 storage:{local,session},alarms:{create(){},onAlarm:ev()},windows:{getAll:async()=>[],create:async()=>({id:2,tabs:[tab]})},
 tabs:{query:async()=>[tab],get:async()=>tab,update:async()=>tab,create:async()=>tab,getZoomSettings:async()=>({mode:'automatic',scope:'per-tab'}),setZoomSettings:async()=>{}},
 scripting:{executeScript:async o=>o.args?.length===2&&typeof o.args[0]==='boolean'?[{result:{r:{ok:true,value},hidden:false,data:0,ka:'ok'}}]:[{}]}};
let poll;vm.runInNewContext(fs.readFileSync(path.join(__dirname,'../background.js'),'utf8'),{chrome,navigator:{userAgent:''},URL,setTimeout,clearTimeout,setInterval:(f,ms)=>{assert.equal(ms,1000);poll=f;},fetch:async()=>{throw 0},AbortController,console});
const wait=()=>new Promise(r=>setTimeout(r,30)),counts=()=>sent.filter(m=>m.type==='count').length;
(async()=>{
 await wait();onMessage({type:'ack',state:'ok',embeds:[]});await poll();await wait();assert.equal(counts(),0);await new Promise(r=>setTimeout(r,500));
 assert(counts()>0);assert(local.d.known[C]);
 onMessage({type:'ack',state:'ignored',channel:C,embeds:[]});await wait();assert(!local.d.known[C]);
 let n=counts();await poll();await wait();assert.equal(counts(),n);assert(!local.d.known[C]);
 onMessage({type:'ack',state:'ok',channel:C,embeds:[]});await wait();value='2201';await poll();await wait();assert(counts()>n);assert.equal(sent.filter(m=>m.type==='count').pop().count,'2201');
 console.log('9 disconnect / reconnect / 1 s polling assertions passed');process.exit(0);
})().catch(e=>{console.error(e);process.exit(1);});
