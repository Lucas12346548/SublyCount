// Lit les abonnés récents dans YouTube Studio : la liste complète (« Tout afficher ») avec la date de chacun, sinon la carte du tableau de bord.
// YouTube n'y met que les abonnements publics.
// La page est repérée par son titre et ses lignes, pas par ses noms internes : YouTube les change souvent.
(()=>{
 const wait=ms=>new Promise(r=>setTimeout(r,ms));
 const kids=n=>[...(n.shadowRoot?n.shadowRoot.children:[]),...(n.children||[])];
 const up=n=>n.parentElement||(n.getRootNode&&n.getRootNode().host)||null;
 const own=n=>[...n.childNodes].filter(c=>c.nodeType===3).map(c=>c.data).join('').replace(/\s+/g,' ').trim();
 function walk(n,visit){visit(n);for(const k of kids(n))walk(k,visit);}
 const skip=n=>/^(SCRIPT|STYLE|TEMPLATE|SVG|BUTTON)$/i.test(n.tagName);
 function texts(n,out=[]){if(skip(n))return out;const t=own(n);if(t)out.push(t);for(const k of kids(n))texts(k,out);return out;}
 function images(n,out=[]){if(heading(n)){out.push(n);return out;}if(/^(IMG|YT-IMG-SHADOW)$/.test(n.tagName)){out.push(n);return out;}for(const k of kids(n))images(k,out);return out;}
 const isTitle=t=>t.length<45&&/abonn|subscri|suscri|inscri|iscritt/i.test(t)&&/r[ée]cent|recient|derni|latest|neue|ultim|últim/i.test(t);
 const isCount=t=>/^[\d\s.,\u00a0\u202f]*\d[\d\s.,\u00a0\u202f]*\s*(k|m|md|mio|mrd)?\s*(d[’'])?(abonn|subscri|suscri|inscri|iscritt|$)/i.test(t)||/^(aucun|no)\s+(abonn|subscri)/i.test(t);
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
 // ---- Liste complète ----
 const plain=t=>t.toLowerCase().normalize('NFD').replace(/[\u0300-\u036f.]/g,'').replace(/[’']/g,' ').trim();
 const months={};let monthsFor=null;
 function monthOf(word,lang){
  if(monthsFor!==lang){monthsFor=lang;for(const l of ['fr','en','es','de','it','pt',lang])for(const month of ['short','long'])for(const day of [undefined,'numeric'])for(let m=0;m<12;m++){let p=[];try{p=new Intl.DateTimeFormat(l,{month,day}).formatToParts(new Date(2024,m,5));}catch{}const w=p.find(x=>x.type==='month');if(w)months[plain(w.value)]=m;}}
  return months[word];
 }
 // Date écrite dans la page -> minuit de ce jour, ou 0.
 function dayOf(text,lang,now=new Date()){
  if(!text||text.length>34)return 0;const t=plain(text),at=(y,m,d)=>{const x=new Date(y,m,d);return m>=0&&m<12&&x.getDate()===d&&y>2004&&x<=new Date(now.getTime()+172800000)?x.getTime():0;},back=n=>at(now.getFullYear(),now.getMonth(),now.getDate()-n)||new Date(now.getFullYear(),now.getMonth(),now.getDate()-n).getTime();
  if(/^(aujourd hui|today|hoy|heute|oggi|hoje)$/.test(t))return back(0);if(/^(hier|yesterday|ayer|gestern|ieri|ontem)$/.test(t))return back(1);
  let m=t.match(/^(?:il y a|hace|vor|ha)?\s*(\d+)\s*(secondes?|minutes?|min|heures?|h|hours?|seconds?|jours?|j|days?|semaines?|weeks?|segundos?|minutos?|horas?|dias?|semanas?|sekunden?|minuten?|stunden?|tage?n?|wochen?)(?: ago)?$/);
  if(m&&/^(il|hace|vor|ha)\b|ago$/.test(t)){const n=+m[1],u=m[2];if(/^(sec|min|seg|sek)/.test(u))return new Date(now.getTime()-n*60000).setHours(0,0,0,0);if(/^(h|std|stu)/.test(u))return new Date(now.getTime()-n*3600000).setHours(0,0,0,0);return back(/^(j|d|t)/.test(u)?n:n*7);}
  m=t.match(/^(\d{4})[-/](\d{1,2})[-/](\d{1,2})$/);if(m)return at(+m[1],m[2]-1,+m[3]);
  m=text.trim().match(/^(\d{1,2})[/.-](\d{1,2})[/.-](\d{2}|\d{4})$/);if(m){let first='day';try{first=new Intl.DateTimeFormat(lang||'fr').formatToParts(now).find(p=>p.type==='day'||p.type==='month').type;}catch{}const y=+m[3]<100?2000+ +m[3]:+m[3];return first==='day'?at(y,m[2]-1,+m[1]):at(y,m[1]-1,+m[2]);}
  let month,day=0,year=0;for(const w of t.split(/[\s,]+/).filter(Boolean)){if(/^\d{4}$/.test(w)&&!year)year=+w;else if(/^\d{1,2}(er|st|nd|rd|th)?$/.test(w)&&!day)day=parseInt(w);else{const k=monthOf(w,lang);if(k!==undefined&&month===undefined)month=k;else if(!/^(de|del|le|of|the|di)$/.test(w))return 0;}}
  if(month===undefined||!day)return 0;if(year)return at(year,month,day);return at(now.getFullYear(),month,day)||at(now.getFullYear()-1,month,day);
 }
 globalThis.sublycountDayOf=dayOf;
 // Une ligne : le plus petit bloc qui contient une seule date et un nom.
 function dated(box,lang){
  const marks=[],out=[],taken=new Set();walk(box,n=>{if(!skip(n)&&dayOf(own(n),lang))marks.push(n);});
  for(const mark of marks){
   const day=dayOf(own(mark),lang);
   for(let row=up(mark),k=0;row&&k<8;row=row===box?null:up(row),k++){
    const lines=texts(row);if(lines.filter(t=>dayOf(t,lang)).length>1)break;const rest=lines.filter(t=>!dayOf(t,lang));if(!rest.length||rest.length===1&&isCount(rest[0]))continue;
    const name=rest[0];if(!taken.has(row)&&!isTitle(name)&&name.length<=100){taken.add(row);out.push({name,day});}break;
   }
  }
  return out;
 }
 const all=/^(tout (afficher|voir)|(afficher|voir) tout|(see|view|show) all|(ver|mostrar) (todo|todos|tudo|todas)|alle (ansehen|anzeigen)|(mostra|vedi|visualizza) tutt[oi])$/;
 function openList(doc){
  const titles=[];walk(doc.body,n=>{if(!skip(n)&&isTitle(own(n)))titles.push(n);});
  for(const title of titles){let card=title;for(let k=0;k<9&&(card=up(card))&&card!==doc.body;k++){let hit=null;walk(card,n=>{if(!hit&&(all.test(plain(own(n)))||all.test(plain(n.getAttribute('aria-label')||''))))hit=n;});if(!hit)continue;
   for(let n=hit,j=0;n&&j<5;n=up(n),j++)if(/^(BUTTON|A)$/.test(n.tagName)||n.getAttribute('role')==='button'){n.click();return true;}hit.click();return true;}}
  return false;
 }
 function listBox(doc){let found=null;walk(doc.body,n=>{if(n.getAttribute('role')!=='dialog'&&!/DIALOG/.test(n.tagName))return;const r=n.getBoundingClientRect();if(r.width<200||r.height<80)return;if(texts(n).some(t=>/abonn|subscri|suscri|inscri|iscritt/i.test(t)))found=n;});return found;}
 globalThis.sublycountReadList=async(doc,limit=16)=>{
  if(!openList(doc))return null;const lang=doc.documentElement.lang||navigator.language;let last=-1,sorts=0,best=[];
  for(let k=0;k<limit;k++){
   await wait(500);const box=listBox(doc);if(!box)continue;const list=dated(box,lang);if(!list.length||list.length!==last){last=list.length;continue;}best=list;
   // Triée autrement que par date : un clic sur la colonne Date, deux au plus.
   if(sorts<2&&list.some((r,i)=>i&&r.day>list[i-1].day)){let head=null;walk(box,n=>{const t=own(n);if(!head&&!skip(n)&&t.length<40&&/^(date|fecha|data|datum|abonniert am)/i.test(t))head=n;});if(head){sorts++;last=-1;head.click();continue;}}
   return list;
  }
  return best.length?best:null;
 };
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
    if(frame){try{doc=frame.contentDocument;}catch{doc=null;}if(!doc||!doc.location||!doc.location.href.startsWith('https://studio.youtube.com/')){if(k>29)return {error:'cadre'};continue;}}
    const names=globalThis.sublycountRecentRows(doc);
    if(names&&names.length){await wait(700);const card=globalThis.sublycountRecentRows(doc)||names;let rows=null;try{rows=await globalThis.sublycountReadList(doc);}catch{}return rows?{rows}:{names:card};}
    if(names&&++empty>12)return {names:[]};
   }
   return {error:'introuvable'};
  }finally{if(frame)frame.remove();globalThis.sublycountRecentBusy=false;}
 };
})();
