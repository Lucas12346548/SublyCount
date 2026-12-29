// Dernier abonné : choix du nom, avec et sans dates, et lectures prévues après une hausse.
const fs=require('fs'),vm=require('vm'),assert=require('assert'),path=require('path');
const source=fs.readFileSync(path.join(__dirname,'../background.js'),'utf8'),cut=(a,b)=>source.slice(source.indexOf(a),source.indexOf(b));
let now=1e12;const ctx={clock:()=>now,recentPlan:{},recentSeen:{},recent:{},Date,Set,Math,Number};vm.runInNewContext(cut('function planRecent','async function readInTab'),ctx);
const D=864e5,list=(...r)=>({rows:r.map(([name,day])=>({name,day:day*D}))}),pick=(old,found,at=7)=>JSON.parse(JSON.stringify(ctx.pickRecent(old,found,at)));let n=0;const is=(r,name,at)=>{assert.equal(r.name,name);if(at!==undefined)assert.equal(r.at,at);n++;return r;};
// Ancienne version bloquée sur un vieux nom de la carte : la liste corrige tout de suite, sans prétendre l'avoir vu arriver.
let r=is(pick({name:'Gros',at:5,names:['Gros','Vieux']},list(['Gros',3],['Neuf',20],['Vieux',1])),'Neuf',0);assert.equal(r.day,20*D);assert.equal(r.note,'liste');
r=is(pick(r,list(['Neuf',20],['Gros',3],['Vieux',1]),8),'Neuf',0);
r=is(pick(r,list(['Neuf',20],['Tom',20],['Gros',3]),9),'Tom',9);                 // même jour : le nouveau gagne, où qu'il soit dans la liste
r=is(pick(r,list(['Neuf',20],['Tom',20],['Gros',3]),10),'Tom',9);
r=is(pick(r,list(['Neuf',20],['Tom',20],['Ressorti',2]),11),'Tom',9);              // un ancien qui remonte n'est pas un nouveau
r=is(pick(r,list(['Neuf',20],['Gros',3]),12),'Neuf',0);                            // Tom s'est désabonné
r=is(pick(r,{names:['Gros','Neuf']},13),'Neuf',0);assert.equal(r.note,'carte');    // liste illisible : la carte ne ramène pas un vieux nom
r=is(pick(r,{names:['Gros','Zoé']},14),'Zoé',14);
r=is(pick(r,{rows:[]},15),'Zoé',14);is(pick(undefined,{names:[]}),'');
is(pick(undefined,{names:['Seul']}),'Seul',0);
// Une hausse reste notée après la lecture du nom : la fenêtre sait si le nom vient avant ou après.
r=pick({...r,rise:20,gain:1},{names:['Zoé']},21);assert(r.rise===20&&r.rise>r.at);n++;r=pick(r,{names:['Zoé','Max']},22);assert(r.name==='Max'&&r.at>r.rise);n++;
// Un abonné par seconde pendant une minute : la première lecture part au bout de 5 secondes.
ctx.planRecent('c','10');ctx.recentPlan.c=[];let first=0;for(let k=1;k<=60;k++){now+=1000;ctx.planRecent('c',String(10+k));if(!first&&ctx.recentPlan.c.some(t=>t<=now))first=k;}
assert(first&&first<=7);n++;assert(ctx.recentPlan.c.length<=8);n++;
console.log(n+' last subscriber assertions passed');
