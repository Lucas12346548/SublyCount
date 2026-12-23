const fs=require('fs'),vm=require('vm'),assert=require('assert'),path=require('path');
let value='2199',notify,reads=0;const sent=[],microtasks=[];
const context={document:{body:{querySelectorAll:()=>[]},querySelectorAll:()=>[]},chrome:{runtime:{sendMessage:async m=>sent.push(m)}},queueMicrotask:f=>microtasks.push(f),MutationObserver:class{constructor(f){notify=f}observe(){}},sublycountLocate:()=>{reads++;return {ok:true,value}}};
const script=fs.readFileSync(path.join(__dirname,'../live.js'),'utf8');vm.createContext(context);vm.runInContext(script,context);assert.equal(sent.length,1);
value='2200';notify();notify();notify();assert.equal(microtasks.length,1);microtasks.shift()();assert.equal(sent.length,2);
notify();microtasks.shift()();assert.equal(sent.length,2);
vm.runInContext(script,context);assert.equal(sent.length,2);
assert.deepEqual(Object.keys(sent[0]),['type']);assert.equal(reads,3);
console.log('7 live notification assertions passed (mutation triggered, no polling timer)');

// Observe the same open shadow roots that the detector traverses.
const shadow={querySelectorAll:()=>[]},observed=[];let shadowChanged;
const shadowContext={document:{body:{querySelectorAll:()=>[{shadowRoot:shadow}]},querySelectorAll:()=>[]},chrome:{runtime:{sendMessage:async()=>{}}},queueMicrotask:f=>f(),MutationObserver:class{constructor(cb){shadowChanged=cb}observe(root){observed.push(root)}},sublycountLocate:()=>({ok:true,value:'2199'})};
vm.createContext(shadowContext);vm.runInContext(script,shadowContext);assert(observed.includes(shadow));
const nested={querySelectorAll:()=>[]};shadowChanged([{addedNodes:[{nodeType:1,shadowRoot:nested,querySelectorAll:()=>[]}]}]);assert(observed.includes(nested));
console.log('2 shadow DOM observer assertions passed');

let resize;let resizeSent=0;
const resizeContext={addEventListener:(name,fn)=>{if(name==='resize')resize=fn},document:{body:{querySelectorAll:()=>[]},querySelectorAll:()=>[]},chrome:{runtime:{sendMessage:async()=>{resizeSent++}}},queueMicrotask:fn=>fn(),MutationObserver:class{observe(){}},sublycountLocate:()=>({ok:true,value:'2200'})};
vm.createContext(resizeContext);vm.runInContext(script,resizeContext);assert.equal(resizeSent,1);resize();assert.equal(resizeSent,2);
console.log('2 resize / unchanged-count refresh assertions passed');
