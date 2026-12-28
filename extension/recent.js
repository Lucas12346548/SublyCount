// Lit la carte « Abonnés récents » du tableau de bord YouTube Studio. YouTube n'y met que les abonnements publics.
// La page est repérée par son titre et ses lignes, pas par ses noms internes : YouTube les change souvent.
(()=>{
 const kids=n=>[...(n.shadowRoot?n.shadowRoot.children:[]),...(n.children||[])];
 const up=n=>n.parentElement||(n.getRootNode&&n.getRootNode().host)||null;
 const own=n=>[...n.childNodes].filter(c=>c.nodeType===3).map(c=>c.data).join('').replace(/\s+/g,' ').trim();
 function walk(n,visit){visit(n);for(const k of kids(n))walk(k,visit);}
 const skip=n=>/^(SCRIPT|STYLE|TEMPLATE|SVG|BUTTON)$/i.test(n.tagName);
 function texts(n,out=[]){if(skip(n))return out;const t=own(n);if(t)out.push(t);for(const k of kids(n))texts(k,out);return out;}
 function images(n,out=[]){if(heading(n)){out.push(n);return out;}if(/^(IMG|YT-IMG-SHADOW)$/.test(n.tagName)){out.push(n);return out;}for(const k of kids(n))images(k,out);return out;}
 const isTitle=t=>t.length<45&&/abonn|subscri|suscri|inscri|iscritt/i.test(t)&&/r[ée]cent|recient|derni|latest|neue|ultim|últim/i.test(t);
 const isCount=t=>/^[\d\s.,\u00a0\u202f]*\d[\d\s.,\u00a0\u202f]*\s*(k|m|md|mio|mrd)?\s*(d[’'])?(abonn|subscri|suscri|inscri|iscritt|$)/i.test(t)||/^(aucun|no|ning[úu]n|sin)\s+(abonn|subscri|suscri)/i.test(t);
 const heading=n=>/^H[1-6]$/.test(n.tagName)||n.getAttribute('role')==='heading';
 // Images entre le titre de la carte et le titre suivant.
 function after(list,title){const i=list.findIndex(n=>heading(n)&&(n===title||n.contains(title)));list=list.slice(i+1);const end=list.findIndex(heading);return i<0?list.filter(n=>!heading(n)):end<0?list:list.slice(0,end);}
 // Chaque ligne a une image de profil et un nom.
 function rows(card,title){
  const names=[],counted=[],top=title.getBoundingClientRect();let last=top.bottom;
  for(const image of after(images(card),title)){
   // Une ligne de la carte est sous son titre et juste après la précédente. Au-delà, c'est une autre carte.
   const box=image.getBoundingClientRect();if(box.top<top.top||box.left<top.left-60||box.left>top.left+450)continue;
   if(box.top-last>130)break;
   let row=image;while(row&&row!==card&&!texts(row).length)row=up(row);
   if(!row||row===card||images(row).filter(i=>!heading(i)).length>1)continue;
   const lines=texts(row),name=lines.find(t=>!isCount(t));if(name&&!isTitle(name)&&name.length<=100&&!names.includes(name)){names.push(name);if(lines.some(t=>isCount(t)&&/\p{L}{4}/u.test(t)))counted.push(name);last=box.bottom;}
  }
  return counted; // sans nombre d'abonnés sous le nom, la ligne peut venir d'une autre carte : elle est ignorée
 }
 globalThis.sublycountRecentRows=doc=>{
  const titles=[];if(doc.body)walk(doc.body,n=>{if(!skip(n)&&isTitle(own(n)))titles.push(n);});
  for(const title of titles){let card=title;for(let k=0;k<9&&(card=up(card))&&card!==doc.body;k++){const found=rows(card,title);if(found.length)return found;}}
  return titles.length?[]:null;
 };
 const wait=ms=>new Promise(r=>setTimeout(r,ms));
 // channel : lecture dans un cadre invisible de la page intégrée. Sans channel : lecture de la page elle-même.
 globalThis.sublycountReadRecent=async channel=>{
  if(globalThis.sublycountRecentBusy)return {error:'occupe'};globalThis.sublycountRecentBusy=true;let frame=null;
  try{
   if(channel){
    frame=document.createElement('iframe');frame.src='https://studio.youtube.com/channel/'+channel;frame.tabIndex=-1;frame.setAttribute('aria-hidden','true');
    frame.style.cssText='position:fixed;left:0;top:0;width:1280px;height:1600px;border:0;opacity:0;pointer-events:none;z-index:-1';document.documentElement.append(frame);
   }
   let empty=0;
   for(let k=0;k<50;k++){
    await wait(500);let doc=document;
    if(frame){try{doc=frame.contentDocument;}catch{doc=null;}if(!doc||!doc.location||!doc.location.href.startsWith('https://studio.youtube.com/')){if(k>9)return {error:'cadre'};continue;}}
    const names=globalThis.sublycountRecentRows(doc);
    if(names&&names.length){await wait(700);return {names:globalThis.sublycountRecentRows(doc)||names};}
    if(names&&++empty>12)return {names:[]};
   }
   return {error:'introuvable'};
  }finally{if(frame)frame.remove();globalThis.sublycountRecentBusy=false;}
 };
})();
