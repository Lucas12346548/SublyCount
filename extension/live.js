// Event-driven exact counter notification. No credentials or page contents sent.
(()=>{
 if(globalThis.sublycountLive)return;
 let last=null,pending=false;
 function read(){
  pending=false;
  try{
   const r=typeof globalThis.sublycountLocate==='function'?globalThis.sublycountLocate(false):null;
   if(!r||!r.ok||r.value===last)return;
   last=r.value;
   chrome.runtime.sendMessage({type:'counter-changed'}).catch(()=>{last=null;});
  }catch{}
 }
 const watched=new WeakSet();
 function discover(root){
  if(!root||watched.has(root))return;
  watched.add(root);observer.observe(root,{subtree:true,childList:true,characterData:true,attributes:true,attributeFilter:['aria-label']});
  for(const element of root.querySelectorAll('*'))if(element.shadowRoot)discover(element.shadowRoot);
 }
 const observer=new MutationObserver(records=>{
  // MutationObserver on body does not cross shadow DOM boundaries.
  for(const record of records||[])for(const node of record.addedNodes||[]){
   if(node.nodeType!==1)continue;
   if(node.shadowRoot)discover(node.shadowRoot);
   for(const element of node.querySelectorAll('*'))if(element.shadowRoot)discover(element.shadowRoot);
  }
  if(pending)return;pending=true;queueMicrotask(read);
 });
 discover(document.body);
 // A custom element can attach a shadow root without adding a light-DOM node.
 // Sampling calls rescan as recovery; established roots update by events.
 function rescan(){for(const element of document.querySelectorAll('*'))if(element.shadowRoot)discover(element.shadowRoot);}
 if(typeof globalThis.addEventListener==='function')globalThis.addEventListener('resize',()=>{last=null;if(!pending){pending=true;queueMicrotask(read);}});
 // Dernière réponse de données reçue de YouTube : prouve que la page suit encore le direct. Seule la date est gardée.
 let data=0;
 try{new PerformanceObserver(list=>{for(const e of list.getEntries())if(/\/youtubei\/v1\//.test(e.name)&&!/log|feedback|heartbeat/i.test(e.name.split('?')[0])&&(e.responseStatus===undefined||e.responseStatus===200))data=Date.now();}).observe({type:'resource'});}catch{}
 globalThis.sublycountLive={observer,rescan,data:()=>data};read();
})();
