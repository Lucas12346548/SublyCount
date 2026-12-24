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
 console.log(n+' recent subscribers assertions passed');await b.close();})().catch(e=>{console.error(e.message);process.exit(1);});
