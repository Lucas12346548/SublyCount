// Pages Studio dans leurs propres fenêtres : jamais d'onglet créé dans le navigateur.
const fs=require('fs'),vm=require('vm'),assert=require('assert'),path=require('path');
const channel='UC'+'a'.repeat(22),other='UC'+'b'.repeat(22),token='a'.repeat(32);
const page=(c,x='')=>`https://studio.youtube.com/channel/${c}/analytics/hub_overview/explore?entity_type=CHANNEL&entity_id=${c}&explore_type=SUBSCRIBERS${x}`;
// La page d'attente porte le jeton, puis laisse la place à YouTube Studio.
const studio=u=>{const m=/^chrome-extension:\/\/x\/ouvre\.html#([a-f0-9]{32})\|(.+)$/.exec(u);assert(m,u);return decodeURIComponent(m[2]);};
const local={counts:{[channel]:'2201'},known:{[channel]:{url:page(channel)},[other]:{url:page(other)}}},session={},messages=[],created=[],removed=[],scripts=[];
const types={1:'normal',2:'app'};let next=500;
let tabs=[{id:10,windowId:1,url:page(channel),status:'complete'},{id:11,windowId:1,url:'https://example.com/',status:'complete'},{id:20,windowId:2,url:page(other),status:'complete'}];
const event={addListener(){}},storage=d=>({get:async k=>JSON.parse(JSON.stringify(typeof k==='string'?{[k]:d[k]}:Object.fromEntries(k.map(x=>[x,d[x]])))),set:async v=>Object.assign(d,JSON.parse(JSON.stringify(v)))});
const chrome={runtime:{id:'x',getURL:p=>'chrome-extension://x/'+p,getManifest:()=>({version:'2.22.0'}),connectNative:()=>({postMessage:m=>messages.push(m),onMessage:event,onDisconnect:event}),onMessage:event,onStartup:event,onInstalled:event},
 storage:{local:storage(local),session:storage(session)},alarms:{create(){},onAlarm:event},
 windows:{get:async id=>({id,type:types[id]||'popup'}),getAll:async()=>[{id:1}],create:async o=>{const id=next++,tab={id:next++,windowId:id,url:studio(o.url),status:'complete'};types[id]=o.type;created.push(o);tabs.push(tab);return {id,tabs:[tab]};}},
 tabs:{query:async q=>tabs.filter(t=>q.windowId?t.windowId===q.windowId:t.url.startsWith('https://studio.youtube.com/')),get:async id=>{const t=tabs.find(t=>t.id===id);if(!t)throw Error('absent');return t;},create:async()=>{throw Error('onglet interdit');},update:async()=>{},remove:async id=>{removed.push(id);tabs=tabs.filter(t=>t.id!==id);},getZoomSettings:async()=>({mode:'automatic',scope:'per-tab'}),setZoomSettings:async()=>{}},
 scripting:{executeScript:async o=>{if(o.args)scripts.push(o);return [{}];}}};
const ctx={URL,Promise,Date,Map,Set,AbortController,console,setTimeout,clearTimeout,setInterval(){},navigator:{userAgent:'Chrome/157'},chrome};
vm.createContext(ctx);let src=fs.readFileSync(path.join(__dirname,'../background.js'),'utf8');src=src.replace(/connect\(\);\nsetInterval\(poll, POLL_MS\);\npoll\(\);\s*$/,'');vm.runInContext(src,ctx);
(async()=>{
 let checks=0;const check=condition=>{assert(condition);checks++},pass=async()=>{while(vm.runInContext('docking',ctx))await new Promise(r=>setTimeout(r,1));await ctx.ensureDocks(tabs.filter(t=>t.url.startsWith('https://studio')));}; // un passage lancé par le script lui-même finit d'abord
 await pass();check(created.length===0&&!scripts.some(s=>/^[a-f0-9]{32}$/.test(s.args[0])));
 const A={channel,slot:0,token},B={channel:other,slot:1,token:'b'.repeat(32)};
 await ctx.onHostMessage({type:'ack',state:'ok',embeds:[A,B]});await pass();
 check(created.length===1&&created[0].type==='popup'&&created[0].url.includes('#'+token+'|')&&studio(created[0].url)===page(channel)); // compte 1 : nouvelle fenêtre
 check(session.docked[other+':1'].tabId===20);                                          // compte 2 : fenêtre --app adoptée
 check(removed.length===1&&removed[0]===10&&tabs.some(t=>t.id===11));                   // doublon fermé, autre onglet intact
 check(scripts.some(s=>s.args[0]===token)&&scripts.some(s=>s.args[0]===B.token));
 await pass();check(created.length===1&&removed.length===1);
 // Reconnexion Google dans la fenêtre intégrée : elle est gardée.
 const own=tabs.find(t=>t.id===session.docked[channel+':0'].tabId);own.url='https://accounts.google.com/';await pass();check(created.length===1);own.url=page(channel);
 // Compte 2 déconnecté : seule sa fenêtre se ferme.
 await ctx.onHostMessage({type:'ack',state:'ok',embeds:[A]});await pass();check(removed.at(-1)===20&&tabs.includes(own)&&!session.docked[other+':1']);
 // Sa chaîne est oubliée : aucune page ne revient dans le navigateur. L'autre reste connue.
 check(!local.known[other]&&!!local.known[channel]);
 // Réponse refusée sans liste : les fenêtres intégrées restent.
 await ctx.onHostMessage({type:'ack',state:'rejected'});await pass();check(tabs.includes(own)&&!removed.includes(own.id));
 // Chaîne jamais lue dans ce profil : rien n'est ouvert.
 const unknown='UC'+'q'.repeat(22);await ctx.onHostMessage({type:'ack',state:'ok',embeds:[A,{channel:unknown,slot:1,token:B.token}]});await pass();check(created.length===1);
 // Même chaîne pour les deux comptes : deux fenêtres.
 await ctx.onHostMessage({type:'ack',state:'ok',embeds:[A,{channel,slot:1,token:B.token}]});await pass();check(created.length===2&&session.docked[channel+':0'].tabId!==session.docked[channel+':1'].tabId);
 await ctx.onHostMessage({type:'ack',state:'app_offline'});await pass();check(created.length===2);
 let timedOut=false;try{await ctx.deadline(new Promise(()=>{}),10)}catch{timedOut=true}check(timedOut);
 // Une fenêtre bloquée ne retarde pas la lecture du nombre.
 vm.runInContext('port={postMessage:m=>reported.push(m)};appOnline=true;',Object.assign(ctx,{reported:[]}));
 const actualHandleTab=ctx.handleTab;ctx.ensureDocks=()=>new Promise(()=>{});
 // Regression from screenshot: same channel in two panels, one on dashboard.
 ctx.handleTab=actualHandleTab;ctx.ensureEmbedded=async()=>{};
 const zooms=[];ctx.chrome.tabs.getZoomSettings=async()=>({mode:'automatic',scope:'per-origin'});ctx.chrome.tabs.setZoomSettings=async(id,settings)=>zooms.push({id,...settings});
 tabs=[{id:101,windowId:11,url:'https://studio.youtube.com/channel/'+channel+'/analytics'},{id:102,windowId:12,url:'https://studio.youtube.com/channel/'+channel}];
 session.docked={[channel+':0']:{tabId:101},[channel+':1']:{tabId:102}};
 ctx.reported=[];ctx.sample=async tab=>tab.id===101?{r:{ok:true,value:'2201'},hidden:false}:{r:{ok:false,reason:'open_live_counter'}};
 await ctx.poll();await vm.runInContext("Promise.all([...liveJobs.values()].map(j=>j.promise))",ctx);check(ctx.reported.some(m=>m.type==='count'&&m.count==='2201'));
 check(zooms.length===2&&zooms.every(z=>z.scope==='per-tab'));
 // An exception in the other tab cannot prevent the first tab's next reading.
 ctx.reported=[];ctx.sample=async tab=>{if(tab.id===102)throw Error('navigating');return {r:{ok:true,value:'2202'},hidden:false}};
 await ctx.poll();await vm.runInContext("Promise.all([...liveJobs.values()].map(j=>j.promise))",ctx);check(ctx.reported.some(m=>m.type==='count'&&m.count==='2202'));
 // A frozen second reader cannot delay another poll or the first reader.
 let releaseSlow;ctx.sample=async tab=>tab.id===102?new Promise(resolve=>{releaseSlow=resolve}):{r:{ok:true,value:'2203'},hidden:false};
 ctx.reported=[];await ctx.poll();await new Promise(resolve=>setTimeout(resolve,20));
 check(ctx.reported.some(m=>m.type==='count'&&m.count==='2203'));
 ctx.sample=async tab=>tab.id===102?new Promise(resolve=>{releaseSlow=resolve}):{r:{ok:true,value:'2204'},hidden:false};
 await ctx.poll();await new Promise(resolve=>setTimeout(resolve,20));check(ctx.reported.some(m=>m.type==='count'&&m.count==='2204'));
 ctx.sample=async()=>({r:{ok:false,reason:'not_found'}});releaseSlow({r:{ok:false,reason:'not_found'}});
 await vm.runInContext('Promise.all([...liveJobs.values()].map(j=>j.promise))',ctx);
 ctx.noteClosedTab(101,{[channel+':0']:{tabId:101},[other+':1']:{tabId:102}});
 check(vm.runInContext('closedAt['+JSON.stringify(channel)+']>0',ctx));
 check(vm.runInContext('closedAt['+JSON.stringify(other)+']===undefined',ctx));
 // L'heure du PC recule d'une heure : l'horloge des délais continue d'avancer.
 const real=Date.now,before=vm.runInContext('clock()',ctx);Date.now=()=>real()-3600000;const after=vm.runInContext('clock()',ctx);await new Promise(r=>setTimeout(r,30));check(after>=before&&vm.runInContext('clock()',ctx)>=after+20);Date.now=real;
 await ctx.onHostMessage({type:'ack',state:'closing',embeds:[]});check(vm.runInContext('appOnline===false',ctx));
 const closed=created.length;await ctx.embedOne(channel,{slot:0,token});check(created.length===closed);
 console.log(checks+' dedicated-tab / routing / timeout assertions passed');
})().catch(e=>{console.error(e);process.exit(1)});
