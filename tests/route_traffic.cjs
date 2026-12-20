// Hinh hoc Mercator va trang thai lop giao thong, khong goi API that.
const assert=require('node:assert/strict');
const fs=require('node:fs'),vm=require('node:vm');
const geometry=require('../web/route-traffic.js');
const point=geometry.unproject(512*100.5,512*100.5,8);
assert(Math.abs(geometry.project(point,8)[0]-512*100.5)<1e-6);
assert.deepEqual(geometry.normalize([[[0,0],[0,0]],[[1,1],[2,2],null,[3,3],[4,4]]]),[[[1,1],[2,2]],[[3,3],[4,4]]]);
assert.deepEqual(geometry.clip([-1,5],[11,5],{left:0,right:10,top:0,bottom:10}),[[0,5],[10,5]]);
assert.equal(geometry.clip([-1,-1],[11,-1],{left:0,right:10,top:0,bottom:10}),null);
const bound=(w,s,e,n)=>({getWest:()=>w,getSouth:()=>s,getEast:()=>e,getNorth:()=>n});
const line=[[106.68,10.76],[106.72,10.8]];
const plan=geometry.plan([line],bound(106.6,10.7,106.8,10.9),16);
assert(plan&&plan.w<=2048&&plan.h<=2048&&plan.tiles.length<=25);
for(const tile of plan.tiles){
  assert(tile.x>=0&&tile.x<2**tile.z&&tile.y>=0&&tile.y<2**tile.z);
  const box={left:tile.x*512-8,right:(tile.x+1)*512+8,top:tile.y*512-8,bottom:(tile.y+1)*512+8};
  assert(plan.pixels.some(points=>points.slice(1).some((p,i)=>geometry.clip(points[i],p,box))));
}
assert.equal(geometry.plan([line],bound(100,0,101,1),14),null);
assert.equal(geometry.plan([],bound(106,10,107,11),14),null);
// Hai chang phai duoc ve cung mot mask, khong noi ngang khoang thieu duong.
const operations=[];
geometry.mask(new Proxy({}, {get:(_,key)=> (...args)=>operations.push([key,...args]),set:()=>true}),
  {width:10,box:{left:0,top:0},pixels:[[[0,0],[10,10]],[[30,30],[40,40]]]});
assert.equal(operations.filter(([name])=>name==='stroke').length,1);
assert.equal(operations.filter(([name])=>name==='moveTo').length,2);

const elements=new Map();
for(const id of ['traffic','traffic-status','traffic-panel','traffic-legend'])
  elements.set(id,{textContent:'',classList:{add(){},remove(){}},setAttribute(k,v){this[k]=v;}});
let fetches=0;
const context={RouteTrafficGeometry:geometry,$:id=>elements.get(id),document:{getElementById:id=>elements.get(id)},
  setTimeout,clearTimeout,AbortController,fetch:()=>{fetches++;throw Error('unexpected network');}};
vm.createContext(context);vm.runInContext(fs.readFileSync(require.resolve('../web/traffic.js'),'utf8'),context);
const listeners={};let source=null,layer=null;
const map={getLayer:()=>layer,getSource:()=>source,removeLayer(){layer=null},removeSource(){source=null},
  on:(event,fn)=>listeners[event]=fn,off:event=>delete listeners[event]};
context.setupTraffic(map,false);elements.get('traffic').onclick();assert.equal(fetches,0);
assert.match(elements.get('traffic-status').textContent,/TOMTOM_API_KEY/);
context.setupTraffic(map,true);elements.get('traffic').onclick();assert.equal(fetches,0);
assert.equal(elements.get('traffic')['aria-pressed'],'true');
context.updateTrafficRoute([]);assert.equal(source,null);
listeners.remove();assert.equal(elements.get('traffic')['aria-pressed'],'false');
assert.equal(Object.keys(listeners).length,0);
console.log('Route traffic geometry/state: mask, tile bounds, gaps, missing route/key, cleanup PASS');
