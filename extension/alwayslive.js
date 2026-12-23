// YouTube Studio arrête la mise à jour en direct quand sa page est cachée (jeu en plein écran, logiciel réduit).
// Cette page est affichée dans SublyCount : elle se considère toujours visible. Rien n'est lu ni envoyé ici.
(()=>{
 if(window.sublycountAlwaysLive)return;Object.defineProperty(window,'sublycountAlwaysLive',{value:true});
 const reallyHidden=Object.getOwnPropertyDescriptor(Document.prototype,'hidden').get;
 const isHidden=()=>reallyHidden.call(document);
 Object.defineProperty(document,'hidden',{configurable:true,get:()=>false});
 Object.defineProperty(document,'visibilityState',{configurable:true,get:()=>'visible'});
 for(const target of [window,document])target.addEventListener('visibilitychange',e=>e.stopImmediatePropagation(),true);
 // Le navigateur suspend les animations d'une page cachée : le nombre ne changerait plus.
 const raf=window.requestAnimationFrame.bind(window),caf=window.cancelAnimationFrame.bind(window),pending=new Map();let id=0;
 window.requestAnimationFrame=callback=>{
  const key=++id,entry={};const run=time=>{if(!pending.delete(key))return;caf(entry.frame);clearTimeout(entry.timer);callback(time);};
  pending.set(key,entry);entry.frame=raf(run);entry.timer=setTimeout(()=>{if(isHidden())run(performance.now());},100);return key;
 };
 window.cancelAnimationFrame=key=>{const entry=pending.get(key);if(!entry)return;pending.delete(key);caf(entry.frame);clearTimeout(entry.timer);};
})();
