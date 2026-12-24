'use strict';
// SublyCount — service worker.
// Chemin principal : Native Messaging (hôte local sublycount-host.exe, enregistré par le logiciel).
//   -> aucune clé à copier, Chrome n'autorise que cette extension, et le port ouvert garde ce service worker éveillé.
// Chemin de secours : HTTP local 127.0.0.1 avec la clé de liaison (mode manuel de la version 1.9).
// Données envoyées : identifiant public de chaîne, nombre exact, état de l'onglet, adresse de la page Studio. Rien d'autre.

const HOST = 'com.sublycount.app';
const BASE = 'http://127.0.0.1:18765';
const POLL_MS = 1000;
const CHANNEL_RE = /\/channel\/(UC[A-Za-z0-9_-]{20,30})(?:\/|$)/;
const VERSION = chrome.runtime.getManifest().version;
const CODE = '2.20.0';     // version de ce fichier : le navigateur peut garder l'ancien après une mise à jour

let port = null;
let attempt = 0;
let reconnectTimer = null;
let appOnline = false;
let lastAck = 0;
let hostError = '';
let tick = 0;
let polling = false;
const lastCount = {};      // dernier nombre accepté par chaîne
const suspect = {};        // nombre inhabituel en attente de confirmation
const cooldown = {};       // chaîne -> date avant laquelle ne pas renvoyer
const lastOpen = {};       // chaîne -> dernière tentative d'ouverture d'onglet
const lastNav = {};        // onglet -> dernière navigation automatique
let embedRequests = [];
const docked = {};
const tabChannels=new Map();
const embedJobs = new Map();
const view = {};           // chaîne -> état affiché dans la fenêtre de l'extension

const channelOf = url => { try { const u = new URL(url); return u.origin === 'https://studio.youtube.com' ? (u.pathname.match(CHANNEL_RE) || [])[1] || null : null; } catch { return null; } };
const liveUrl = id => `https://studio.youtube.com/channel/${id}/analytics/tab-overview/period-default/explore?entity_type=CHANNEL&entity_id=${id}&time_period=4_weeks&explore_type=SUBSCRIBERS`;
const browserName = () => /Edg\//.test(navigator.userAgent) ? 'edge' : (navigator.brave ? 'brave' : 'chrome');
const store = async o => { try { await chrome.storage.local.set(o); } catch { /* sans gravité */ } };
const get = async k => { try { return await chrome.storage.local.get(k); } catch { return {}; } };
const online = () => navigator.onLine !== false;
const hello = () => post({ type: 'hello', v: VERSION, browser: browserName(), online: online() });

let shownStatus = '', statusAt = 0;
// Écrit seulement quand quelque chose change, ou toutes les 10 secondes.
async function publishStatus() {
  const now = JSON.stringify([port ? appOnline : null, hostError, Object.entries(view).map(([c, v]) => [c, v.state, v.count, v.app, v.slot, v.hidden])]);
  if (now === shownStatus && Date.now() - statusAt < 10000) return;
  shownStatus = now; statusAt = Date.now();
  await store({ ui: {
    native: port ? (appOnline ? 'ok' : 'app_offline') : 'host_missing',
    hostError, version: VERSION, updated: Date.now(),
    channels: Object.entries(view).map(([channel, v]) => ({ channel, ...v }))
  } });
}

// ---------- Liaison native ----------
function connect() {
  if (port) return;
  let p;
  try { p = chrome.runtime.connectNative(HOST); } catch (e) { hostError = String(e.message || e); schedule(); return; }
  port = p; hostError = '';
  p.onMessage.addListener(onHostMessage);
  p.onDisconnect.addListener(() => {
    hostError = (chrome.runtime.lastError && chrome.runtime.lastError.message) || 'Hôte arrêté';
    if (port === p) port = null;
    appOnline = false; embedRequests=[]; publishStatus(); schedule();
  });
  hello();
}

// Logiciel fermé : le relais s'arrête et l'extension dort. Elle se réveille quand une page Studio s'ouvre,
// et le logiciel en ouvre une dès son lancement. Aucun processus ne reste pour rien.
let asleep = false, called = false, offlineSince = 0;
function rest() {
  asleep = true; appOnline = false; offlineSince = 0; embedRequests = [];
  if (reconnectTimer) { clearTimeout(reconnectTimer); reconnectTimer = null; }
  if (port) { const p = port; port = null; try { p.disconnect(); } catch {} }
  chrome.storage.session.set({ asleep: true }).catch(() => {}); publishStatus();
}
function wakeUp() {
  if (!asleep && port) return;
  called = true; asleep = false; attempt = 0; offlineSince = 0; chrome.storage.session.set({ asleep: false }).catch(() => {}); connect();
}

// Reconnexion espacée (2 s, 4 s … 60 s) : un hôte absent ne doit jamais provoquer de boucle rapide.
function schedule() {
  if (reconnectTimer || asleep) return;
  const delay = Math.min(60000, 2000 * 2 ** Math.min(attempt++, 5));
  reconnectTimer = setTimeout(() => { reconnectTimer = null; connect(); }, delay);
}

function post(message) {
  if (!port) return false;
  try { port.postMessage(message); return true; } catch { return false; }
}

const newer = (a, b) => { const x = String(a).split('.').map(Number), y = String(b).split('.').map(Number); for (let i = 0; i < 3; i++) { if ((x[i] || 0) > (y[i] || 0)) return true; if ((x[i] || 0) < (y[i] || 0)) return false; } return false; };

async function onHostMessage(m) {
  attempt = 0;
  if (m && m.type === 'wake') { hello(); return; } // le logiciel vient de démarrer
  if (!m || m.type !== 'ack') return;
  lastAck = Date.now();
  embedRequests = Array.isArray(m.embeds) ? m.embeds.filter(e=>e&&/^UC[A-Za-z0-9_-]{20,30}$/.test(e.channel)&&/^[a-f0-9]{32}$/.test(e.token)&&(e.slot===0||e.slot===1)) : [];
  // Chaque lancement du logiciel a ses propres jetons : les délais de la session d'avant ne comptent plus.
  const session=embedRequests.map(e=>e.token).join();
  if(session&&session!==appSession){appSession=session;for(const o of [dockAt,lastOpen,closedAt])for(const k of Object.keys(o))delete o[k];setTimeout(poll,0);}
  if (m.state === 'closing') { rest(); return; }
  if (m.state !== 'app_offline') offlineSince = 0; else if (!offlineSince) offlineSince = Date.now(); else if (Date.now() - offlineSince > 10000) { rest(); return; }
  const wasOnline=appOnline;appOnline = m.state !== 'app_offline' && m.state !== 'closing';
  if(!wasOnline&&appOnline){for(const channel of Object.keys(lastOpen))delete lastOpen[channel];if(embedRequests.length)setTimeout(poll,0);} // logiciel ouvert : pages préparées sans attendre
  if (m.channel && /^UC[A-Za-z0-9_-]{20,30}$/.test(m.channel)) {
    if (m.state === 'ignored') {
      cooldown[m.channel] = Date.now() + 300000;
      // Compte déconnecté dans le logiciel : ne plus rouvrir sa page toute seule.
      const { known = {} } = await get('known');
      if (known[m.channel]) { delete known[m.channel]; await store({ known }); }
    } else if (m.state === 'ok') delete cooldown[m.channel]; // reconnecté : lecture immédiate
    if (view[m.channel]) view[m.channel].app = m.state;
    if (view[m.channel] && Number.isInteger(m.slot) && m.slot >= 0) view[m.channel].slot = m.slot;
  }
  // Mise à jour automatique : le logiciel a copié une version plus récente dans le dossier de l'extension.
  if (m.extLatest && newer(m.extLatest, VERSION)) {
    const { reloadedFor } = await get('reloadedFor');
    if (reloadedFor !== m.extLatest) { await store({ reloadedFor: m.extLatest }); chrome.runtime.reload(); }
  }
  publishStatus();
}

// ---------- Filtre anti-valeur aberrante ----------
// Un grand saut est confirmé par deux lectures identiques avant d'être transmis (animation de chiffres, mauvais bloc lu).
function accept(channel, count) {
  const n = Number(count), last = lastCount[channel];
  if (last === undefined || Math.abs(n - last) <= Math.max(50, last * 0.05)) { lastCount[channel] = n; delete suspect[channel]; return true; }
  const s = suspect[channel];
  if (s && s.n === n) { lastCount[channel] = n; delete suspect[channel]; return true; }
  suspect[channel] = { n };
  return false;
}

// Move only the chosen Studio tab, preserving its profile/session and tab id.
// The title marker allows the Windows app to find this dedicated window only.
const deadline = (promise, ms=5000) => {
 let timer;
 return Promise.race([promise,new Promise((_,reject)=>{timer=setTimeout(()=>reject(new Error('Timeout')),ms);})]).finally(()=>clearTimeout(timer));
};
async function ensureEmbedded(tab,channel){
 const requests=appOnline?embedRequests.filter(e=>e.channel===channel):[];
 for(const request of requests){
  const key=channel+':'+request.slot;
  if(!embedJobs.has(key)){const job=embedOne(channel,request).finally(()=>embedJobs.delete(key));embedJobs.set(key,job);}
  await embedJobs.get(key);
 }
}
let appSession='';
const closedAt={};         // chaîne -> fermeture de sa page intégrée
const dockAt={};           // clé -> dernière création de fenêtre
const leftStudio={};       // onglet -> passages de suite hors de YouTube Studio
const marked={};           // onglet -> { token, at } : marqueur posé dans le titre
const isMarked=(id,token)=>!!marked[id]&&marked[id].token===token&&Date.now()-marked[id].at<15000;
const cleanUntil={};       // chaîne -> fin de la période où les onglets en double sont fermés
async function dockedRecords(){
 let stored={};try{stored=(await chrome.storage.session.get('docked')).docked||{};}catch{}
 return {...stored,...docked};
}
async function rememberDock(key,record){
 docked[key]=record;const all=await dockedRecords();
 try{await chrome.storage.session.set({docked:all});}catch{}
}
// Fenêtre de l'application (--app) ou popup ne contenant que la page Studio de cette chaîne.
async function freeWindow(channel,records,key){
 const used=new Set(Object.entries(records).filter(([k])=>k!==key).map(([,v])=>v.tabId));
 // Une page que le logiciel vient d'ouvrir n'a encore que pendingUrl : elle compte déjà, sinon une deuxième s'ouvrirait.
 for(const candidate of await chrome.tabs.query({})){
  if(channelOf(candidate.url||candidate.pendingUrl)!==channel||used.has(candidate.id))continue;
  try{
   const w=await chrome.windows.get(candidate.windowId);if(w.type!=='app'&&w.type!=='popup')continue;
   if((await chrome.tabs.query({windowId:candidate.windowId})).length===1)return candidate;
  }catch{}
 }
 return null;
}
// La page vit dans sa propre fenêtre, que le logiciel affiche chez lui. Aucun onglet n'est créé dans le navigateur.
async function embedOne(channel, request) {
 if(!appOnline)return;
 const key=channel+':'+request.slot,records=await dockedRecords();let tab=null;
 // Une fenêtre déjà intégrée est gardée, même pendant une reconnexion Google.
 if(records[key]){try{tab=await chrome.tabs.get(records[key].tabId);docked[key]=records[key];}catch{delete docked[key];}}
 if(!tab){
  tab=await freeWindow(channel,records,key);
  if(!tab){
   if(Date.now()-(dockAt[key]||0)<20000)return;
   dockAt[key]=Date.now();
   const {known={}}=await get('known');if(!appOnline)return;
   const target=(known[channel]&&known[channel].url)||liveUrl(channel);
   const w=await chrome.windows.create({url:chrome.runtime.getURL('ouvre.html')+'#'+request.token+'|'+encodeURIComponent(target),type:'popup',focused:false,width:600,height:560});
   tab=w.tabs&&w.tabs[0]||(await chrome.tabs.query({windowId:w.id}))[0];if(!tab)return;
  }
  await rememberDock(key,{tabId:tab.id,windowId:tab.windowId});
  cleanUntil[channel]=Date.now()+30000;
 }
 if(channelOf(tab.url)===null){
  // Page d'attente restée en place : la page Studio est redemandée.
  if(String(tab.url||'').startsWith(chrome.runtime.getURL('ouvre.html'))&&tab.status==='complete'&&Date.now()-(dockAt[key]||0)>4000){dockAt[key]=Date.now();await chrome.tabs.update(tab.id,{url:liveUrl(channel)});}
  // Adresse hors de YouTube Studio, page chargée : Google demande de se reconnecter.
  if(tab.status==='complete'&&(!tab.url||/^https:\/\/accounts\.google\./.test(tab.url))){if((leftStudio[tab.id]=(leftStudio[tab.id]||0)+1)>1)post({type:'signin',channel});}
  return; // marquée dès que l'adresse est connue
 }
 delete leftStudio[tab.id];
 // Déjà marquée pour ce lancement : contrôle toutes les 15 secondes, ou dès que la page change.
 if(isMarked(tab.id,request.token))return;
 // Page ouverte par une ancienne version : rechargée avant d'être marquée, sinon deux marqueurs se disputeraient le titre.
 // Page en cours de chargement : marquée tout de suite, le logiciel l'affiche pendant qu'elle se charge.
 if(tab.status!=='loading'&&!(await ensureLive(tab)))return;
 await isolateZoom(tab.id);
 await chrome.tabs.update(tab.id,{autoDiscardable:false,active:true});
 await chrome.scripting.executeScript({target:{tabId:tab.id},injectImmediately:true,args:[request.token],func:token=>{
  if(!document.head)return;
  const prefix='[SUBLYCOUNT:'+token+'] ';
  if(globalThis.sublycountWindowMarker?.token===token)return;
  if(globalThis.sublycountWindowMarker?.observer)globalThis.sublycountWindowMarker.observer.disconnect();
  const apply=()=>{const plain=document.title.replace(/^(?:\[(?:SUBLYCOUNT|WELLOXX):[a-f0-9]{32}\]\s*)+/, '');const next=prefix+plain;if(document.title!==next)document.title=next;};
  apply();const observer=new MutationObserver(apply);
  observer.observe(document.head,{childList:true,subtree:true,characterData:true});
  globalThis.sublycountWindowMarker={token,observer};
 }});
 if(tab.status!=='loading')marked[tab.id]={token:request.token,at:Date.now()};
}

function isSubscriberPage(url){
 try{const u=new URL(url),channel=channelOf(url);return !!channel&&u.pathname.startsWith('/channel/'+channel+'/analytics/')&&u.pathname.endsWith('/explore')&&u.searchParams.get('entity_type')==='CHANNEL'&&u.searchParams.get('entity_id')===channel&&u.searchParams.get('explore_type')==='SUBSCRIBERS';}catch{return false;}
}
async function reportStudio(tab,embedStatus){
 if(!isSubscriberPage(tab.url))return;
 const message={type:'studio',channel:channelOf(tab.url),url:tab.url,v:VERSION,embedStatus};
 if(port&&post(message))return;
 const {pairKey}=await get('pairKey');if(!pairKey)return;
 const controller=new AbortController(),timer=setTimeout(()=>controller.abort(),3500);
 try{
  const response=await fetch(BASE+'/bridge',{method:'POST',headers:{'Content-Type':'application/json',Authorization:'Bearer '+pairKey},body:JSON.stringify(message),signal:controller.signal,credentials:'omit'});
  if(response.ok)await onHostMessage(await response.json());
 }catch{}finally{clearTimeout(timer);}
}

let docking=false;
async function ensureDocks(tabs){
 if(!appOnline||docking)return;docking=true;
 try{
  const records=await dockedRecords(),wanted=new Set(embedRequests.map(e=>e.channel+':'+e.slot));
  // Compte déconnecté ou chaîne changée : sa fenêtre n'a plus de raison d'exister.
  for(const [key,record] of Object.entries(records))if(!wanted.has(key)){
   delete docked[key];delete records[key];await chrome.storage.session.set({docked:records});
   try{await chrome.tabs.remove(record.tabId);}catch{}
  }
  const {known={}}=await get('known');
  await Promise.all([...new Set(embedRequests.map(e=>e.channel))].map(async channel=>{
   // Seul le profil où cette chaîne a déjà été lue peut ouvrir sa page.
   const present=tabs.some(t=>channelOf(t.url)===channel);
   // Page fermée : rouverte seulement si le logiciel a répondu depuis, donc s'il n'est pas en train de se fermer.
   if(!present&&(!known[channel]||(closedAt[channel]&&lastAck<closedAt[channel]+300)))return;
   try{await ensureEmbedded(null,channel);}catch(e){hostError='Fenêtres : '+String(e.message||e);}
  }));
  // Onglets en double restés dans le navigateur : fermés seulement juste après l'intégration.
  const now=await dockedRecords(),used=new Set(Object.values(now).map(r=>r.tabId));
  for(const tab of tabs){
   const channel=channelOf(tab.url);
   if(!channel||used.has(tab.id)||!isSubscriberPage(tab.url)||!(Date.now()<(cleanUntil[channel]||0)))continue;
   const requests=embedRequests.filter(e=>e.channel===channel);
   if(!requests.length||!requests.every(e=>now[e.channel+':'+e.slot]))continue;
   try{await chrome.tabs.remove(tab.id);}catch{}
  }
 }catch(e){hostError='Fenêtres : '+String(e.message||e);}
 finally{docking=false;}
}

// Zoom is scoped to a managed tab, never to all Studio tabs of the profile.
async function isolateZoom(tabId){
 try{const settings=await chrome.tabs.getZoomSettings(tabId);
  if(settings.mode!=='automatic'||settings.scope!=='per-tab')await chrome.tabs.setZoomSettings(tabId,{mode:'automatic',scope:'per-tab'});
 }catch{} // A closing tab must not block another counter.
}
// ---------- Dernier abonné public ----------
// Lu au démarrage, après chaque hausse du compteur, puis toutes les 30 minutes. Une seule lecture à la fois.
const recent={};           // chaîne -> { name, at, note, names }
const recentPlan={};       // chaîne -> dates des prochaines lectures
const recentSeen={};       // chaîne -> dernier nombre vu
const scratch=new Set();   // onglets de lecture, fermés aussitôt
let recentBusy=false,recentReady=null;
const loadRecent=()=>recentReady||=(async()=>{const {recent:saved={}}=await get('recent');for(const [k,v] of Object.entries(saved))if(!recent[k])recent[k]=v;
 try{const {scratch:left=[]}=await chrome.storage.session.get('scratch');for(const id of left)chrome.tabs.remove(id).catch(()=>{});}catch{}})();
function planRecent(channel,count){
 const n=Number(count),before=recentSeen[channel],now=Date.now();recentSeen[channel]=n;
 if(before===undefined)recentPlan[channel]=[now+8000];
 else if(n>before)recentPlan[channel]=[5000,40000,150000,600000].map(d=>now+d);
}
// Un nom absent de la lecture précédente est le dernier arrivé. Sinon le dernier connu reste.
function pickRecent(old,names,now){
 if(!names.length)return {...old,name:old?.name||'',at:old?.at||0,names:old?.names||[],note:old?.name?'ok':'vide'};
 const fresh=old&&old.names&&old.names.length?names.find(n=>!old.names.includes(n)):null;
 const keep=old&&old.name&&names.includes(old.name);
 return {name:fresh||(keep?old.name:names[0]),at:fresh?now:keep?old.at||0:0,names:names.slice(0,30),note:'ok'};
}
async function readInTab(channel){
 let id=null;const url='https://studio.youtube.com/channel/'+channel;
 try{
  const wins=await chrome.windows.getAll({windowTypes:['normal']});
  if(wins.length)id=(await chrome.tabs.create({windowId:wins[wins.length-1].id,url,active:false})).id;
  else{const w=await chrome.windows.create({url,state:'minimized'});id=(w.tabs&&w.tabs[0]||(await chrome.tabs.query({windowId:w.id}))[0]).id;}
  scratch.add(id);await chrome.storage.session.set({scratch:[...scratch]});
  for(let k=0;k<40;k++){const t=await chrome.tabs.get(id);if(t.status==='complete')break;await new Promise(f=>setTimeout(f,500));}
  return await runRecent(id,null);
 }finally{if(id!==null){try{await chrome.tabs.remove(id);}catch{}scratch.delete(id);chrome.storage.session.set({scratch:[...scratch]}).catch(()=>{});}}
}
async function runRecent(tabId,channel){
 await chrome.scripting.executeScript({target:{tabId},files:['recent.js']});
 const [out]=await deadline(chrome.scripting.executeScript({target:{tabId},args:[channel],func:c=>globalThis.sublycountReadRecent(c)}),35000);
 return out&&out.result||{error:'introuvable'};
}
async function checkRecent(){
 if(recentBusy||!appOnline)return;const now=Date.now();
 const channel=Object.keys(recentPlan).find(c=>embedRequests.some(e=>e.channel===c)&&recentPlan[c].some(t=>t<=now));if(!channel)return;
 recentBusy=true;recentPlan[channel]=recentPlan[channel].filter(t=>t>now);
 try{
  await loadRecent();const records=await dockedRecords(),request=embedRequests.find(e=>e.channel===channel),record=records[channel+':'+request.slot];
  let out={error:'cadre'};
  const {recentTab}=await get('recentTab');
  if(record&&recentTab!==VERSION)out=await runRecent(record.tabId,channel);
  // Si YouTube refuse le cadre, un onglet en arrière-plan prend le relais quelques secondes.
  if(out.error==='cadre'){if(record)await store({recentTab:VERSION});out=await readInTab(channel);}
  if(out.names){const old=recent[channel],next=pickRecent(old,out.names,Date.now());recent[channel]=next;if(next.name!==old?.name&&next.at)recentPlan[channel]=[];await store({recent});}
  else if(out.error!=='occupe')recent[channel]={...recent[channel],note:recent[channel]?.name?'ok':'introuvable'};
 }catch(e){hostError='Abonnés récents : '+String(e.message||e);recent[channel]={...recent[channel],note:recent[channel]?.name?'ok':'introuvable'};}
 finally{recentBusy=false;if(!recentPlan[channel].length)recentPlan[channel]=[Date.now()+1800000];}
}

// ---------- Lecture des onglets Studio ----------
const scanned={};          // onglet -> dernière recherche de nouveaux blocs dans la page
async function sample(tab) {
  // La page signale elle-même chaque changement. Cette lecture sert de contrôle : elle ne parcourt toute la page que toutes les 15 secondes.
  const run = scan => chrome.scripting.executeScript({ target: { tabId: tab.id }, args: [scan, VERSION], func: (scan, version) => {
    if (!globalThis.sublycountLive || typeof globalThis.sublycountLocate !== 'function' || globalThis.sublycountDetectorVersion !== version) return null;
    if (scan) globalThis.sublycountLive.rescan();
    return { r: globalThis.sublycountLocate(false), hidden: document.hidden, data: globalThis.sublycountLive.data(), ka: (globalThis.sublycountKeepAwake && globalThis.sublycountKeepAwake.state) || 'off' };
  } });
  try {
    const scan = Date.now() - (scanned[tab.id] || 0) > 15000; if (scan) scanned[tab.id] = Date.now();
    let [res] = await deadline(run(scan));
    if (!res || !res.result) { // onglet ouvert avant l'installation ou la mise à jour de l'extension
      await deadline(chrome.scripting.executeScript({ target: { tabId: tab.id }, files: ['detector.js', 'keepawake.js', 'live.js'] }));
      [res] = await deadline(run(true));
    } else if (!res.result.r.ok && !scan) [res] = await deadline(run(true));
    return res && res.result ? res.result : null;
  } catch { return null; }
}

const dockingChecks=new Map();
function scheduleEmbedding(tab,channel){
 if(dockingChecks.has(channel)||(view[channel]?.state==='ok'&&isMarked(tab.id,embedRequests.find(e=>e.channel===channel)?.token)))return;
 const task=(async()=>{
  let status='Demande de fenêtre dédiée envoyée';
  try{
   await reportStudio(tab,status);
   await deadline(ensureEmbedded(tab,channel));
   status=embedRequests.some(e=>e.channel===channel)?'Fenêtre dédiée préparée · rattachement Windows en attente':'Aucune demande de fenêtre reçue du logiciel';
  }catch(e){status='Préparation fenêtre : '+String(e.message||e).slice(0,180);}
  view[channel]={...view[channel],embedStatus:status};
  await reportStudio(tab,status);
 })().finally(()=>dockingChecks.delete(channel));
 dockingChecks.set(channel,task);
}

const readAt={};           // onglet -> dernière lecture réussie
const steady={};           // onglet -> { n, since } : nombre inchangé depuis
async function sourceTab(channel){
 const records=await dockedRecords(),slots=embedRequests.filter(e=>e.channel===channel).map(e=>e.slot).sort();
 let own=null;
 for(const slot of slots){const r=records[channel+':'+slot];if(!r)continue;const age=Date.now()-(readAt[r.tabId]||0);if(age<6000)return r.tabId;if(age<60000&&own===null)own=r.tabId;}
 return own; // page intégrée en cours de rechargement : on l'attend, sans reprendre un vieil onglet
}
// Page ouverte avant la mise à jour de l'extension : rechargée une fois pour recevoir la protection du direct.
const prepared={};
async function ensureLive(tab){
 if(prepared[tab.id])return true;
 try{const [r]=await deadline(chrome.scripting.executeScript({target:{tabId:tab.id},world:'MAIN',func:()=>window.sublycountAlwaysLive===true}));
  prepared[tab.id]=true;if(r&&r.result===false){await chrome.tabs.reload(tab.id);return false;}
 }catch{}
 return true;
}
// La page reçoit encore des données de YouTube : elle vit, aucun rechargement. Une vérification de sécurité reste faite toutes les 30 minutes.
// Page cachée, nombre inchangé et plus aucune donnée : rechargée de temps en temps pour vérifier le vrai total.
// Si la vérification trouve un écart, la page était bloquée : contrôle chaque minute. Sinon il s'espace jusqu'à 10 minutes.
async function keepFresh(tab,channel,out){
 const s=steady[tab.id];
 const now=Date.now();
 if(!s){steady[tab.id]={n:out.r.value,since:now,wait:120000,check:0};return;}
 if(s.check){s.wait=s.n!==out.r.value?60000:Math.min(600000,s.wait*2);s.check=0;s.n=out.r.value;s.since=now;return;}
 if(s.n!==out.r.value||!out.hidden){s.n=out.r.value;s.since=now;return;}
 if(out.data&&now-out.data<90000&&now-s.since<1800000)return;
 if(now-s.since<s.wait)return;
 s.check=now;try{await chrome.tabs.reload(tab.id);}catch{}
}
const shownIn=new Set();   // onglets dont la page a signalé son compteur
const settling={},misses={},saved={},retryIn={};
async function handleTab(tab, owned) {
  const channel = channelOf(tab.url);
  if (!channel || scratch.has(tab.id)) return;
  tabChannels.set(tab.id,channel);
  if (tab.discarded) { try { await chrome.tabs.reload(tab.id); } catch {} return; }
  try { if (tab.autoDiscardable !== false) await chrome.tabs.update(tab.id, { autoDiscardable: false }); } catch {}
  // Le nombre s'affiche bien avant la fin du chargement : la page est lue dès qu'elle le montre.
  const loading = tab.status === 'loading';
  if (loading && !(isSubscriberPage(tab.url) && shownIn.has(tab.id))) return;
  if (!loading && Object.values(await dockedRecords()).some(r=>r.tabId===tab.id) && !(await ensureLive(tab))) return;
  const out = await sample(tab);
  // Count delivery must never wait for window creation / HWND discovery.
  const embedStatus=out?.r?.note||view[channel]?.embedStatus||'Lecture directe du compteur';
  if(isSubscriberPage(tab.url)||(out&&out.r&&out.r.ok))scheduleEmbedding(tab,channel);
  // Onglet géré par l'extension : page d'erreur (réseau pas encore prêt au démarrage du PC), page quittée ou
  // compteur absent -> retour automatique à la page du compteur, au plus une fois toutes les 30 s.
  const back = async () => {
    if (isSubscriberPage(tab.url)&&embedRequests.some(e=>e.channel===channel))return;
    if (!owned || Date.now() - (lastNav[tab.id] || 0) < 30000) return;
    lastNav[tab.id] = Date.now();
    const { known = {} } = await get('known');
    try { await chrome.tabs.update(tab.id, { url: (known[channel] && known[channel].url) || liveUrl(channel) }); } catch {}
  };
  // Page d'erreur, par exemple sans réseau au démarrage du PC : rechargée après 10, 20, 40 puis 120 secondes.
  const broken = async () => {
    const n=misses[tab.id]=(misses[tab.id]||0)+1;
    if(!online())return; // sans réseau, recharger ne sert à rien : reprise dès son retour
    if(n<4||Date.now()-(lastNav[tab.id]||0)<(retryIn[tab.id]||10000)||!Object.values(await dockedRecords()).some(r=>r.tabId===tab.id))return;
    lastNav[tab.id]=Date.now();retryIn[tab.id]=Math.min(120000,(retryIn[tab.id]||10000)*2);try{await chrome.tabs.reload(tab.id);}catch{}
  };
  const failure=state=>{const previous=view[channel];if(previous?.state==='ok'&&previous.tabId!==tab.id&&Date.now()-previous.at<15000)return;view[channel]={...previous,state};};
  if (!out || !out.r) { failure('no_page'); await back(); if(!loading)await broken(); return; }
  misses[tab.id]=0;delete retryIn[tab.id];
  if (!out.r.ok) { failure(out.r.reason); await back(); return; }
  if (cooldown[channel] && Date.now() < cooldown[channel]) return;
  // Première lecture d'une page : deux fois le même nombre, sauf s'il est déjà connu. Un compteur qui défile encore n'est jamais envoyé.
  if (!readAt[tab.id]) {
    const { counts = {} } = await get('counts'), s = settling[tab.id];
    if (counts[channel] !== out.r.value && !(s && s.value === out.r.value && Date.now() - s.at >= 160)) {
      if (!s || s.value !== out.r.value) settling[tab.id] = { value: out.r.value, at: Date.now() };
      setTimeout(() => chrome.tabs.get(tab.id).then(t => queueLive(t, owned)).catch(() => {}), 180); return;
    }
    delete settling[tab.id];
  }
  readAt[tab.id] = Date.now();
  // Page affichée dans le logiciel prête : elle seule fournit le nombre, jamais un onglet resté en arrière-plan.
  const chosen = await sourceTab(channel);
  if (chosen !== null && chosen !== tab.id) return;
  await keepFresh(tab, channel, out);
  const shown = accept(channel, out.r.value) ? out.r.value : String(lastCount[channel]);
  const url = String(tab.url).slice(0, 600);
  const { known = {} } = await get('known');
  if (!known[channel] || known[channel].url !== url) { known[channel] = { url, seen: Date.now() }; await store({ known }); }
  view[channel] = { ...view[channel], state: 'ok', tabId:tab.id, count: shown, at: Date.now(), hidden: !!out.hidden, ka: out.ka, embedStatus };
  planRecent(channel, shown);
  if (saved[channel] !== shown) { saved[channel] = shown; const { counts = {} } = await get('counts'); await store({ counts: { ...counts, [channel]: shown } }); }
  if (port) post({ type: 'count', channel, count: shown, url, hidden: !!out.hidden, online: online(), ka: out.ka,v:VERSION,embedStatus, last: recent[channel]?.name || '', lastAt: recent[channel]?.at || 0, lastNote: recent[channel]?.note || 'recherche' });
  else await legacySend(channel, shown,url,embedStatus);
}

// ---------- Ouverture automatique des compteurs ----------
async function ensureTabs(tabs) {
  if (!port || !appOnline) return;
  const { known = {} } = await get('known');
  const open = new Set(tabs.map(t => channelOf(t.url)).filter(Boolean));
  for (const [channel, info] of Object.entries(known)) {
    if(!appOnline)return;
    if (embedRequests.some(e => e.channel === channel)) continue; // affichée dans le logiciel, pas dans un onglet
    if (open.has(channel) || Date.now() - (lastOpen[channel] || 0) < 60000) continue;
    lastOpen[channel] = Date.now();
    try {
      const wins = await chrome.windows.getAll({ windowTypes: ['normal'] });
      const url = info.url || liveUrl(channel);
      let tab;
      if (wins.length) tab = await chrome.tabs.create({ windowId: wins[wins.length - 1].id, url, active: false, pinned: true });
      else { const w = await chrome.windows.create({ url, state: 'minimized' }); tab = w.tabs && w.tabs[0]; }
      if (tab) {
        const { owned = {} } = await chrome.storage.session.get('owned');
        owned[tab.id] = channel; await chrome.storage.session.set({ owned });
        await chrome.tabs.update(tab.id, { autoDiscardable: false });
      }
    } catch { /* aucune fenêtre disponible : nouvelle tentative dans une minute */ }
  }
}

// Tout est en place : chaque compte demandé a été lu il y a peu. Le contrôle passe d'une à trois secondes.
const steadyNow = () => appOnline && embedRequests.length > 0 && embedRequests.every(e => view[e.channel]?.state === 'ok' && Date.now() - view[e.channel].at < 7000);
let lastBeat = Date.now(), beats = 0;
function beat() {
  const now = Date.now(), slept = now - lastBeat > 90000; lastBeat = now;
  if (slept && !asleep) { hello(); setTimeout(refreshDocks, 3000); } // sortie de veille
  if (asleep || (++beats % 3 && steadyNow())) return;
  return poll();
}
// Retour d'internet ou sortie de veille : les pages intégrées sont rechargées une fois.
let refreshedAt = 0;
async function refreshDocks() {
  if (!online() || !appOnline || Date.now() - refreshedAt < 10000) return; refreshedAt = Date.now();
  for (const r of Object.values(await dockedRecords())) try { delete retryIn[r.tabId]; delete steady[r.tabId]; await chrome.tabs.reload(r.tabId); } catch {}
}
globalThis.addEventListener?.('offline', () => hello());
globalThis.addEventListener?.('online', () => { hello(); setTimeout(refreshDocks, 1500); });

async function poll() {
  if (polling) return;
  polling = true; tick++;
  try {
    if (port && (!appOnline || Date.now() - lastAck > 20000 && tick % 3 === 0)) hello();
    if (!port && !(await get('pairKey')).pairKey) { await publishStatus(); return; }
    let tabs = [];
    try { tabs = await chrome.tabs.query({ url: 'https://studio.youtube.com/*' }); } catch {}
    let owned = {};
    try { owned = (await chrome.storage.session.get('owned')).owned || {}; } catch {}
    tabs = tabs.filter(t => !scratch.has(t.id));
    loadRecent().then(checkRecent); // jamais attendu non plus
    ensureDocks(tabs); // jamais attendu : la lecture du nombre passe d'abord
    await ensureTabs(tabs);
    let records={};try{records=(await chrome.storage.session.get('docked')).docked||{};}catch{}
    // Read every Studio tab independently. Selecting one tab per channel let
    // a dashboard replace the live counter when both slots used the same channel.
    const managed=new Set(Object.values(records).map(entry=>entry.tabId));
    for(const tab of tabs.filter(tab=>channelOf(tab.url))){
     if(managed.has(tab.id))isolateZoom(tab.id);
     // One in-flight reader per tab: a frozen tab cannot stall the poll loop.
     queueLive(tab,owned[tab.id]!==undefined);
    }
    await publishStatus();
  } finally { polling = false; }
}

// ---------- Mode de secours : HTTP local avec clé manuelle (version 1.9) ----------
async function legacySend(channel, count,url,embedStatus) {
  const { pairKey, assignments = [] } = await get(['pairKey', 'assignments']);
  const a = assignments.find(x => x.channel === channel);
  if (!pairKey || !a) return;
  try {
    const c = new AbortController(), t = setTimeout(() => c.abort(), 3500);
    try { const response=await fetch(BASE + '/ingest', { method: 'POST', headers: { 'Content-Type': 'application/json', Authorization: 'Bearer ' + pairKey }, body: JSON.stringify({ slot: a.slot, count,channel,url,v:VERSION,embedStatus }), signal: c.signal, credentials: 'omit' });if(response.ok){const ack=await response.json();if(ack.type==='ack')await onHostMessage(ack);} }
    finally { clearTimeout(t); }
  } catch { /* logiciel fermé : nouvel essai au prochain cycle */ }
}

// Coalesce bursts but never drop a final change during an in-flight read.
const liveJobs=new Map(),confirming={};
function queueLive(tab,owned=false){
 const current=liveJobs.get(tab.id);
 if(current){current.again=true;current.tab=tab;return;}
 const job={again:true,tab,owned};liveJobs.set(tab.id,job);
 job.promise=(async()=>{try{do{job.again=false;await handleTab(job.tab,job.owned);}while(job.again);await publishStatus();}
 catch(e){hostError='Lecture directe : '+String(e.message||e);}
 finally{liveJobs.delete(tab.id);}})();
}
// ---------- Messages de la fenêtre de l'extension ----------
chrome.runtime.onMessage.addListener((m, sender, reply) => {
  if (!m || sender.id !== chrome.runtime.id) return;
  if(m.type==='counter-changed' && sender.tab && channelOf(sender.tab.url)){
    shownIn.add(sender.tab.id);queueLive(sender.tab);
    // Le logiciel demande deux lectures d'accord avant de croire un nouveau nombre : la deuxième suit aussitôt.
    const id=sender.tab.id;clearTimeout(confirming[id]);confirming[id]=setTimeout(()=>{delete confirming[id];chrome.tabs.get(id).then(t=>queueLive(t)).catch(()=>{});},320);
    reply({ok:true});return;
  }
  if (m.type === 'forget' && /^UC[A-Za-z0-9_-]{20,30}$/.test(m.channel)) {
    (async () => {
      const { known = {} } = await get('known'); delete known[m.channel]; await store({ known });
      delete view[m.channel]; delete lastCount[m.channel]; cooldown[m.channel] = Date.now() + 86400000;
      reply({ ok: true });
    })(); return true;
  }
  if (m.type === 'retry') {
    attempt = 0; if (reconnectTimer) { clearTimeout(reconnectTimer); reconnectTimer = null; }
    wakeUp(); poll().then(() => reply({ ok: true })); return true;
  }
});

// A zoom/navigation event wakes only its tab; other counters continue reading.
chrome.tabs.onZoomChange?.addListener(async change=>{
 try{const tab=await chrome.tabs.get(change.tabId);if(channelOf(tab.url))queueLive(tab);}catch{}
});
chrome.tabs.onUpdated?.addListener((id,change,tab)=>{
 if(asleep&&!scratch.has(id)&&channelOf(change.url||tab.url||''))wakeUp(); // le logiciel vient d'ouvrir sa page
 if(change.status==='loading'){delete marked[id];shownIn.delete(id);delete readAt[id];delete settling[id];} // nouvelle page
 if(change.status==='complete'&&channelOf(tab.url))queueLive(tab);
 else if(appOnline&&!scratch.has(id)&&channelOf(change.url||(change.status==='loading'?tab.url:'')))poll();
});
// Closing a managed Studio window (including app shutdown) must not immediately
// reopen it while the service worker is still waiting for the offline ACK.
function noteClosedTab(tabId,records){
 for(const [key,record] of Object.entries(records))if(record.tabId===tabId){
  const channel=key.split(':')[0];if(/^UC[A-Za-z0-9_-]{20,30}$/.test(channel)){lastOpen[channel]=closedAt[channel]=Date.now();delete dockAt[key];setTimeout(hello,350);}
 }
}
chrome.tabs.onRemoved?.addListener(tabId=>{
 const channel=tabChannels.get(tabId);if(channel)lastOpen[channel]=Date.now();tabChannels.delete(tabId);delete readAt[tabId];delete steady[tabId];delete prepared[tabId];delete settling[tabId];delete misses[tabId];delete retryIn[tabId];delete scanned[tabId];delete leftStudio[tabId];delete marked[tabId];shownIn.delete(tabId);
 noteClosedTab(tabId,docked);
 chrome.storage.session.get('docked').then(value=>noteClosedTab(tabId,value.docked||{})).catch(()=>{});
});
// ---------- Démarrage / réveil ----------
chrome.alarms.create('sublycount-keepalive', { periodInMinutes: 0.5 });
chrome.alarms.onAlarm.addListener(async a => {
  if (a.name !== 'sublycount-keepalive') return; await ready;
  if (!asleep) { connect(); beat(); return; }
  // Page Studio déjà ouverte alors que l'extension dort : le logiciel a pu être lancé sans ouvrir ses pages. Un regard toutes les 2 minutes.
  const { peek = 0 } = await chrome.storage.session.get('peek'); if (Date.now() - peek < 115000) return; await chrome.storage.session.set({ peek: Date.now() });
  try { if ((await chrome.tabs.query({ url: 'https://studio.youtube.com/*' })).some(t => isSubscriberPage(t.url))) wakeUp(); } catch {}
});
chrome.runtime.onStartup.addListener(wakeUp);
chrome.runtime.onInstalled.addListener(wakeUp);
if(CODE!==VERSION)get('codeReload').then(async({codeReload})=>{if(codeReload!==VERSION){await store({codeReload:VERSION});chrome.runtime.reload();}});
// Le navigateur arrête puis relance ce fichier quand il dort : il se souvient du logiciel fermé.
const ready = (async () => { try { const past = !!(await chrome.storage.session.get('asleep')).asleep; asleep = past && !called; } catch {} if (!asleep) { connect(); await poll(); } })();
setInterval(beat, POLL_MS);
