// Lecture de la carte « Abonnés récents » dans un vrai navigateur. Demande Playwright : node recent.cjs [chemin de playwright]
const {chromium}=require(process.argv[2]||'playwright'),assert=require('assert'),path=require('path');
const I='<img width=32 height=32 src="data:image/gif;base64,R0lGODlhAQABAAAAACw=">',row=(n,c)=>`<div style="display:flex">${I}<div><a>${n}</a><div>${c}</div></div></div>`;
const page=(rows,title,h)=>`<body style="display:grid;grid-template-columns:repeat(3,400px);gap:16px;margin:0;align-items:start"><section><${h}>Dernière vidéo</${h}>${I}<a>Ma vidéo d'abonnés récents incroyables et beaucoup trop longue</a></section><section><${h}>Statistiques</${h}><p>Abonnés actuels</p><p>3 156</p></section><section><div><${h}>${title}</${h}><p>28 derniers jours</p></div><div>${rows}</div><button>Tout afficher</button><section style="margin-top:20px"><${h}>Actualités</${h}><p>texte</p>${row('Équipe YouTube','news')}</section></section></body>`;
(async()=>{const b=await chromium.launch(),p=await b.newPage({viewport:{width:1280,height:1600}});let n=0;
 const read=async html=>{await p.setContent(html);await p.addScriptTag({path:path.join(__dirname,'../../recent.js')});return p.evaluate(()=>sublycountRecentRows(document));};
 const check=async(html,want)=>{assert.deepEqual(await read(html),want);n++;};
 for(const h of ['h2','div']){
  await check(page(row('Léa','12 abonnés')+row('Tom','1,2 k abonnés')+row('123','aucun abonné'),'Abonnés récents',h),['Léa','Tom','123'].filter(x=>x!=='123'));
  await check(page(row('Zoé 😀','1 subscriber'),'Recent subscribers',h),['Zoé 😀']);
  await check(page('<p style="height:90px">Aucun abonné récent à afficher</p>','Abonnés récents',h),[]);
 }
 assert.equal(await read('<body><h2>Autre page</h2></body>'),null);n++;
 // Dates écrites par YouTube, dans plusieurs langues. Un nom de chaîne n'est jamais une date.
 const days=await p.evaluate(()=>{const now=new Date(2026,11,29,15),f=(t,l)=>{const d=sublycountDayOf(t,l,now);return d?new Date(d).toLocaleDateString('fr-CA'):'';};return [f('29 déc. 2026','fr'),f('Dec 28, 2026','en'),f('28/12/2026','fr'),f('12/28/2026','en-US'),f('1 dic 2026','es'),f('Hier','fr'),f('il y a 3 jours','fr'),f('2 hours ago','en'),f('31 déc.','fr'),f('Mai 2026','fr'),f('Marie 12','fr'),f('12 abonnés','fr'),f('28 derniers jours','fr'),f('30/02/2026','fr'),f('1er janv. 2026','fr')];});
 assert.deepEqual(days,['2026-12-29','2026-12-28','2026-12-28','2026-12-28','2026-12-01','2026-12-28','2026-12-26','2026-12-29','2026-12-31'.replace('2026','2026'),'','','','','','2026-01-01']);n++;
 // Liste complète ouverte par « Tout afficher », triée par nombre d'abonnés au départ, chargée en retard, noms pièges.
 const months=['janv.','févr.','mars','avr.','mai','juin','juil.','août','sept.','oct.','nov.','déc.'],fr=k=>{const d=new Date();d.setDate(d.getDate()-k);return d.getDate()+' '+months[d.getMonth()]+' '+d.getFullYear();};
 const people=[['Gros',9,'52 k'],['Vieux',20,'900'],['Mai 2026',5,'44'],['Neuf',0,'3'],['123',1,'aucun abonné'],['Léa',0,'12 abonnés']];
 const full=(tag,sortable)=>page(row('Gros','52 k abonnés')+row('Vieux','900 abonnés'),'Abonnés récents','h2').replace('<button>Tout afficher</button>',`<${tag} role="button" id="all"><div>Tout afficher</div></${tag}>`)+`<script>{const P=${JSON.stringify(people.map(q=>[q[0],q[1],fr(q[1]),q[2]]))};let order=P.slice();
 function draw(b){b.innerHTML='<h1>Abonnés</h1><div>28 derniers jours</div><div><span>Chaîne</span><span id="d">Date d’abonnement</span><span>Nombre d’abonnés</span></div>'+order.map(r=>'<div class="r"><div>${I.replace(/'/g,'')}<a>'+r[0]+'</a></div><div>'+r[2]+'</div><div>'+r[3]+'</div><div role="button">S’abonner</div></div>').join('');if(${sortable})b.querySelector('#d').onclick=()=>{order.sort((a,c)=>a[1]-c[1]);draw(b);};}
 document.getElementById('all').onclick=()=>{const b=document.createElement('tp-yt-paper-dialog');b.setAttribute('role','dialog');b.style.cssText='position:fixed;left:50px;top:50px;width:800px;height:700px;display:block';document.body.append(b);b.innerHTML='<h1>Abonnés</h1>';setTimeout(()=>draw(b),900);};}</script>`;
 const list=async html=>{await p.setContent(html);await p.addScriptTag({path:path.join(__dirname,'../../recent.js')});return p.evaluate(()=>sublycountReadRecent(null));};
 let got=await list(full('ytcp-button',true));assert.deepEqual(got.rows.map(r=>r.name),['Neuf','Léa','123','Mai 2026','Gros','Vieux']);n++;
 got=await list(full('ytcp-button',false));assert.equal(got.rows.length,6);const top=Math.max(...got.rows.map(r=>r.day));assert.deepEqual(got.rows.filter(r=>r.day===top).map(r=>r.name),['Neuf','Léa']);n++;
 people.splice(1);got=await list(full('div',true));assert.deepEqual(got.rows.map(r=>r.name),['Gros']);n++;   // un seul abonné
 got=await list(page(row('Zoé','1 abonné'),'Abonnés récents','h2'));assert.deepEqual(got,{names:['Zoé']});n++;       // bouton sans effet : la carte sert
 console.log(n+' recent subscribers assertions passed');await b.close();})().catch(e=>{console.error(e.message);process.exit(1);});
