// Détection du compteur d'abonnés en direct de YouTube Studio (lecture seule du texte affiché).
// Retourne {ok:true,value:"2199"} ou {ok:false,reason:"..."}. Ne lit ni cookie, ni stockage, ni formulaire.
globalThis.sublycountDetectorVersion='2.21.0';
globalThis.sublycountLocate=function(navigate=false){return (()=>{
 // Once identified unambiguously, read the actual DOM nodes independently of
 // their geometry. Never reuse the old number if nodes disappear or URL changes.
 const page=typeof location==='object'?location.href:'';
 const parse=s=>{const text=String(s||'').replace(/[\u200b-\u200f\ufeff]/g,'').trim();return /^(?:\d+|\d{1,3}(?:[\s,.\u202f\u00a0]\d{3})+)$/.test(text)?text.replace(/[\s,.\u202f\u00a0]/g,''):null;};
 const up=e=>e.parentElement||(e.getRootNode&&e.getRootNode().host)||null;
 // Chiffre caché par un cadre étroit : colonne de chiffres défilants.
 const clipped=(el,y,font)=>{let n=0;for(let p=up(el);p&&n<12;p=up(p),n++){const s=getComputedStyle(p);if(/hidden|clip/.test(String(s.overflow)+String(s.overflowY))){const r=p.getBoundingClientRect();if(r.height>0&&r.height<=font*2.5&&(y<r.top-1||y>r.top+r.height+1))return true;}}return false;};
 const opacity=el=>{let o=1,n=0;for(let p=el;p&&n<12;p=up(p),n++){const v=parseFloat(getComputedStyle(p).opacity);if(v>=0)o*=v;}return o;};
 // Lit les chiffres réellement affichés sur la ligne du compteur, comme un oeil : ni ancien chiffre laissé
 // dans la page, ni chiffre hors du cadre. Les animations sont terminées d'abord (figées si la page est cachée).
 const readRow=a=>{
  try{
   if(!a.box||a.box.isConnected!==true||typeof document.createRange!=='function')return null;
   for(const animation of a.box.getAnimations({subtree:true}))try{animation.finish();}catch{}
   const box=a.box.getBoundingClientRect(),row=box.top+a.offset,found=[];let order=0;
   const visit=node=>{
    if(node.nodeType===3){
     const text=node.nodeValue,el=node.parentElement||(node.getRootNode().host);if(!/\d/.test(text)||!el)return;
     const s=getComputedStyle(el),font=parseFloat(s.fontSize);if(font<a.font*.7||font>a.font*1.4||s.visibility==='hidden'||s.display==='none')return;
     const o=opacity(el);if(o<.15)return;
     for(let i=0;i<text.length;i++){if(!/\d/.test(text[i]))continue;
      const range=document.createRange();range.setStart(node,i);range.setEnd(node,i+1);const r=range.getBoundingClientRect(),y=r.top+r.height/2;
      if(r.width<=0||Math.abs(y-row)>font*.5||clipped(el,y,font))continue;
      found.push({digit:text[i],x:r.left+r.width/2,w:r.width,o,order:order++});
     }return;
    }
    if(node.shadowRoot)for(const child of node.shadowRoot.childNodes)visit(child);
    for(const child of node.childNodes||[])visit(child);
   };
   visit(a.box);if(!found.length)return null;
   found.sort((p,q)=>p.x-q.x);const slots=[];
   for(const c of found){const last=slots[slots.length-1];
    if(last&&Math.abs(c.x-last.x)<Math.min(c.w,last.w)*.5){if(c.o>last.o+.1||(Math.abs(c.o-last.o)<=.1&&c.order>last.order))slots[slots.length-1]=c;}else slots.push(c);}
   const value=slots.map(c=>c.digit).join('');return /^(0|[1-9]\d{0,14})$/.test(value)?value:null;
  }catch{return null;}
 };
 const anchor=globalThis.sublycountCounterAnchor;
 if(anchor&&anchor.page===page&&anchor.box){
  const value=readRow(anchor);
  if(value!==null&&Date.now()-anchor.at<60000){
   // Chiffres affichés différents du texte brut : noté pour le journal, sans aucun autre contenu de la page.
   const raw=String(anchor.box.textContent||'').replace(/\D/g,'');
   return raw===value?{ok:true,value}:{ok:true,value,note:'digits|'+value+'|'+raw.slice(0,60)+'|'+String(anchor.box.tagName).toLowerCase()};
  }
 }
 if(anchor&&anchor.page===page&&!anchor.box&&anchor.nodes.every(n=>n.isConnected===true)){
  const parts=anchor.nodes.map(n=>parse(n.textContent||n.innerText));
  const value=parts.every(p=>p!==null)?parts.join(''):'';
  if(/^(0|[1-9]\d{0,14})$/.test(value))return {ok:true,value};
 }
 globalThis.sublycountCounterAnchor=null;
 const all=[];function walk(root){for(const el of root.querySelectorAll('*')){all.push(el);if(el.shadowRoot)walk(el.shadowRoot)}}walk(document);
 const normalize=s=>String(s||'').replace(/[\u200b-\u200f\ufeff]/g,'').replace(/\s+/g,' ').trim();
 const text=normalize((document.body?document.body.innerText:'')+' '+all.filter(e=>e.shadowRoot).map(e=>e.shadowRoot.textContent).join(' '));
 const headingLive=/nombre d['’]abonn[ée]s (?:en temps r[ée]el|en direct)|live subscriber count|real[ -]?time subscriber count|(?:n[úu]mero|recuento|contador|cantidad) de suscriptores (?:en directo|en vivo|en tiempo real)|suscriptores en (?:directo|vivo|tiempo real)/i.test(text);
 // La vue avancée « Abonnés » peut ne pas afficher le titre du compteur en direct.
 let subscriberView=false;
 try{
  const url=new URL(location.href);
  const channel=url.pathname.match(/^\/channel\/(UC[A-Za-z0-9_-]{20,30})\/analytics\/.*\/explore$/)?.[1];
  subscriberView=url.origin==='https://studio.youtube.com'&&Boolean(channel)&&url.searchParams.get('entity_type')==='CHANNEL'&&url.searchParams.get('entity_id')===channel&&url.searchParams.get('explore_type')==='SUBSCRIBERS';
 }catch{}
 const live=headingLive||(subscriberView&&/mise à jour en direct|updating live|updating in real time|actualiz\S+ en (?:directo|vivo|tiempo real)/i.test(text)&&/abonn[ée]s|subscribers|suscriptores/i.test(text));
 const W=innerWidth>0?innerWidth:1920; // fenêtre réduite ou onglet masqué : innerWidth peut valoir 0
 const visible=e=>{const r=e.getBoundingClientRect(),s=getComputedStyle(e);return r.width>0&&r.height>0&&s.visibility!=='hidden'&&s.display!=='none'&&s.opacity!=='0'};
 if(!live){
  if(Boolean(navigate)){
   const button=all.find(e=>visible(e)&&/^(voir le nombre en direct|see live count|ver (?:el )?(?:n[úu]mero|recuento) en (?:directo|vivo|tiempo real))$/i.test(normalize(e.innerText||e.textContent||''))&&(e.matches('button,a,[role=button]')||e.closest('button,a,[role=button]')));
   if(button){(button.closest('button,a,[role=button]')||button).click();return {ok:false,reason:'opening'};}
  }
  return {ok:false,reason:'open_live_counter'};
 }
 const candidates=[];
 for(const el of all){
  const value=normalize(el.innerText||el.textContent||'');
  if(value.length>24||! /^(?:\d+|\d{1,3}(?:[\s,.\u202f\u00a0]\d{3})+)$/.test(value))continue;
  const style=getComputedStyle(el),font=parseFloat(style.fontSize),r=el.getBoundingClientRect();
  if(font<12||!visible(el)||r.height>font*2.3||clipped(el,(r.top+r.bottom)/2,font)||opacity(el)<.15)continue;
  candidates.push({el,value:value.replace(/[\s,.\u202f\u00a0]/g,''),font,r});
 }
 // On privilégie le nombre complet placé près du libellé « Abonnés », pas les totaux de graphique.
 const parent=e=>e.parentElement||(e.getRootNode&&e.getRootNode().host)||null;
 const contains=(a,b)=>{for(let e=b;e;e=parent(e)){if(e===a)return true;}return a.contains(b);};
 const complete=candidates.filter(c=>!candidates.some(p=>p!==c&&p.value.length>c.value.length&&contains(p.el,c.el)));
 const labels=all.filter(e=>visible(e)&&/^(abonn[ée]s|subscribers|suscriptores)$/i.test(normalize(e.innerText||e.textContent||''))).map(e=>e.getBoundingClientRect());
 function labelDistance(c){
  let distance=Infinity;
  for(const r of labels){
   const gap=r.top-c.r.bottom,dx=Math.abs((r.left+r.right-c.r.left-c.r.right)/2);
   if(gap>=-4&&gap<=Math.max(120,c.font*2)&&dx<=Math.max(40,c.r.width*.30))distance=Math.min(distance,Math.max(0,gap)+dx*2);
  }
  return distance;
 }
 for(const c of complete)c.labelDistance=labelDistance(c);
 const linked=complete.filter(c=>Number.isFinite(c.labelDistance));
 const pool=linked.length?linked:complete.filter(c=>c.font>=28);
 pool.sort((a,b)=>(linked.length?a.labelDistance-b.labelDistance:0)||b.font-a.font||b.value.length-a.value.length||a.r.width*a.r.height-b.r.width*b.r.height);
 if(!pool.length)return {ok:false,reason:'not_found'};
 const best=pool[0];
 // Studio découpe parfois le nombre en plusieurs éléments (un par chiffre ou groupe de chiffres) :
 // on recolle les morceaux voisins, de même taille, sur la même ligne.
 const leaves=candidates.filter(c=>!candidates.some(o=>o!==c&&contains(c.el,o.el)));
 const midY=c=>(c.r.top+c.r.bottom)/2;
 let group=leaves.filter(p=>p===best||contains(best.el,p.el)||contains(p.el,best.el));
 if(!group.length)group=[best];
 for(let changed=true;changed;){
  changed=false;
  const L=Math.min(...group.map(g=>g.r.left)),R=Math.max(...group.map(g=>g.r.right)),M=midY(group[0]);
  for(const p of leaves){
   if(group.includes(p)||p.font<best.font*.85||p.font>best.font*1.15||Math.abs(midY(p)-M)>best.font*.6)continue;
   const gap=p.r.left>=R?p.r.left-R:(L>=p.r.right?L-p.r.right:0);
   if(gap<=best.font*.5){group.push(p);changed=true;}
  }
 }
 group.sort((a,b)=>a.r.left-b.r.left);
 const value=group.length>1?group.map(g=>g.value).join(''):best.value;
 const inGroup=c=>c===best||group.some(g=>contains(g.el,c.el)||contains(c.el,g.el));
 const ambiguous=pool.find(c=>!inGroup(c)&&c.font>=best.font*.85&&c.value!==value&&(!linked.length||Math.abs(c.labelDistance-best.labelDistance)<=12));
 if(ambiguous)return {ok:false,reason:'ambiguous'};
 if(!/^(0|[1-9]\d{0,14})$/.test(value))return {ok:false,reason:'not_found'};
 const nodes=parse(best.el.textContent||best.el.innerText)===value?[best.el]:group.map(c=>c.el);
 // Plus petit bloc contenant tout le nombre.
 let box=best.el;while(box&&!group.every(c=>contains(box,c.el)))box=up(box);
 let fresh={page,nodes};
 if(box){const r=box.getBoundingClientRect();fresh={page,nodes,box,offset:(best.r.top+best.r.bottom)/2-r.top,font:best.font,at:Date.now()};const seen=readRow(fresh);if(seen===null)fresh={page,nodes};else{globalThis.sublycountCounterAnchor=fresh;return {ok:true,value:seen};}}
 globalThis.sublycountCounterAnchor=fresh;
 return {ok:true,value};
})();};
