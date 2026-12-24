// Page d'attente : son titre porte déjà le marqueur, le logiciel l'intègre aussitôt. YouTube Studio la remplace ensuite.
{
 const [token,address]=[location.hash.slice(1,33),decodeURIComponent(location.hash.slice(34))];let ok=false;
 try{ok=/^[a-f0-9]{32}$/.test(token)&&new URL(address).origin==='https://studio.youtube.com';}catch{}
 if(ok){document.title='[SUBLYCOUNT:'+token+'] YouTube Studio';setTimeout(()=>location.replace(address),30);}
}
