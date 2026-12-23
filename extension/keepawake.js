// Empêche Chrome de ralentir à 1 mise à jour/minute les minuteurs de cet onglet lorsqu'il est en arrière-plan.
// Méthode documentée par Chrome : une page avec un RTCDataChannel ouvert est exclue du « intensive wake up throttling ».
// Connexion 100 % locale entre deux objets de la page : aucun réseau, aucune caméra, aucun micro.
(()=>{
 if(globalThis.sublycountKeepAwake)return;
 const ka=globalThis.sublycountKeepAwake={state:'starting'};
 let a=null,b=null;
 const close=()=>{try{a&&a.close()}catch{}try{b&&b.close()}catch{}a=b=null;};
 async function open(){
  close();
  try{
   a=new RTCPeerConnection({iceServers:[]});b=new RTCPeerConnection({iceServers:[]});
   a.onicecandidate=e=>{if(e.candidate&&b)b.addIceCandidate(e.candidate).catch(()=>{});};
   b.onicecandidate=e=>{if(e.candidate&&a)a.addIceCandidate(e.candidate).catch(()=>{});};
   const channel=a.createDataChannel('sublycount');
   channel.onopen=()=>{ka.state='ok';};
   channel.onclose=()=>{if(ka.state==='ok'){ka.state='retry';setTimeout(open,5000);}};
   b.ondatachannel=()=>{};
   await a.setLocalDescription(await a.createOffer());
   await b.setRemoteDescription(a.localDescription);
   await b.setLocalDescription(await b.createAnswer());
   await a.setRemoteDescription(b.localDescription);
   setTimeout(()=>{if(ka.state!=='ok'){ka.state='failed';close();}},10000);
  }catch{ka.state='failed';close();}
 }
 open();
})();
