const fs=require('fs'),vm=require('vm'),assert=require('assert'),path=require('path');
const code=fs.readFileSync(path.join(__dirname,'../detector.js'),'utf8');
function element(text,x,y,w,font=72){return {innerText:text,font,getBoundingClientRect(){return {left:x,top:y,right:x+w,bottom:y+font,width:w,height:font}},contains(e){return e===this;}};}
function run(nodes,width=1000){const ctx={document:{body:{innerText:'Nombre d’abonnés en temps réel'},querySelectorAll:()=>nodes},innerWidth:width,innerHeight:800,getComputedStyle:e=>({fontSize:String(e.font),display:'block',visibility:'visible',opacity:'1'})};vm.createContext(ctx);vm.runInContext(code,ctx);return ctx.sublycountLocate();}
const label=element('Abonnés',440,500,120,16);
for(const n of ['2 199','2 200','4'])assert.equal(run([element(n,400,400,200),label]).value,n.replaceAll(' ',''));
assert.equal(run([element('2',400,400,40),element('1',440,400,40),element('9',480,400,40),element('9',520,400,40),label]).value,'2199');
assert.equal(run([element('2 199',400,400,200),element('999',40,100,140),label]).value,'2199');
assert.equal(run([label]).ok,false);assert.equal(run([element('2.20k',400,400,200),label]).ok,false);
console.log('7 exact counter fixture scenarios passed');

// Zoomed/narrow viewport: exact number remains readable even if wider than viewport.
assert.equal(run([element('2 200',400,400,200),label],120).value,'2200');
// Responsive small counter requires its explicit Subscribers label.
assert.equal(run([element('2 200',400,400,100,20),element('Abonnés',400,430,100,12)]).value,'2200');
assert.equal(run([element('99',400,400,100,20)]).ok,false);
console.log('3 zoom / responsive-layout assertions passed');

// Keep reading the actual identified node after zoom / scroll without old geometry.
const node=element('2 200',400,400,200);node.isConnected=true;
let nodes=[node,label];const ctx={location:{href:'https://studio.youtube.com/channel/test/analytics'},document:{body:{innerText:'Nombre d’abonnés en temps réel'},querySelectorAll:()=>nodes},innerWidth:1000,innerHeight:800,getComputedStyle:e=>({fontSize:String(e.font),display:'block',visibility:'visible',opacity:'1'})};
vm.createContext(ctx);vm.runInContext(code,ctx);assert.equal(ctx.sublycountLocate().value,'2200');
node.font=4;node.getBoundingClientRect=()=>({left:0,top:-1000,right:1,bottom:-999,width:1,height:1});node.innerText='2 201';assert.equal(ctx.sublycountLocate().value,'2201');
node.isConnected=false;nodes=[];assert.equal(ctx.sublycountLocate().ok,false);
node.isConnected=true;nodes=[node];ctx.location.href='https://studio.youtube.com/channel/test/dashboard';ctx.document.body.innerText='Tableau de bord';assert.equal(ctx.sublycountLocate().ok,false);
console.log('4 DOM anchor / zoom / scroll / removal / navigation assertions passed');
