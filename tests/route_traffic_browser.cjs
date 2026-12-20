// Chrome, anh traffic gia lap do toan o de kiem tra alpha ngoai tuyen.
const {chromium}=require(process.env.PLAYWRIGHT_MODULE||'playwright');
const path=require('node:path');
(async()=>{
  const browser=await chromium.launch({executablePath:process.env.CHROME_EXE||'C:/Program Files/Google/Chrome/Application/chrome.exe',headless:true});
  try {
    const page=await browser.newPage();
    const errors=[];page.on('pageerror',e=>errors.push(e.message));
    await page.setContent('<div id="traffic-panel"><button id="traffic"></button><div id="traffic-legend"></div><small id="traffic-status"></small></div>');
    await page.addScriptTag({content:'const $=id=>document.getElementById(id);'});
    await page.addScriptTag({path:path.join(__dirname,'../web/route-traffic.js')});
    await page.addScriptTag({path:path.join(__dirname,'../web/traffic.js')});
    await page.evaluate(async()=>{
      const assert=(condition,message)=>{if(!condition)throw Error(message);};
      const tick=()=>new Promise(resolve=>setTimeout(resolve,20));
      const until=async predicate=>{for(let i=0;i<100;i++){if(predicate())return;await tick();}throw Error('timeout');};
      const bitmap=document.createElement('canvas');bitmap.width=bitmap.height=512;
      const ink=bitmap.getContext('2d');ink.fillStyle='red';ink.fillRect(0,0,512,512);
      const blob=await new Promise(resolve=>bitmap.toBlob(resolve));
      let calls=0,pending=[],hold=false;
      window.fetch=async(url,options)=>{
        calls++;
        if(hold)await new Promise(resolve=>pending.push(resolve));
        // Co tinh bo qua AbortSignal de thu chan phan hoi cu bang version.
        return new Response(blob,{status:200});
      };
      const sources={},layers={},events={};
      const bounds={getWest:()=>106.68,getEast:()=>106.73,getSouth:()=>10.76,getNorth:()=>10.80};
      const map={getLayer:id=>layers[id],getSource:id=>sources[id],removeLayer:id=>delete layers[id],removeSource:id=>delete sources[id],
        addSource:(id,data)=>sources[id]=data,addLayer:data=>layers[data.id]=data,moveLayer(){},triggerRepaint(){},
        getBounds:()=>bounds,getZoom:()=>14,on:(event,fn)=>events[event]=fn,off:event=>delete events[event]};
      const lines=[[[106.69,10.77],[106.70,10.77]],[[106.70,10.78],[106.71,10.78]]];
      setupTraffic(map,true);$('traffic').click();await tick();assert(calls===0,'no route must not load tiles');
      updateTrafficRoute(lines);await until(()=>sources['tomtom-flow']);
      const source=sources['tomtom-flow'],plan=RouteTrafficGeometry.plan(lines,bounds,14);
      assert(source.type==='canvas'&&source.animate===false,'static clipped canvas source');
      const alpha=point=>{
        const xy=RouteTrafficGeometry.project(point,plan.zoom);
        return source.canvas.getContext('2d').getImageData(Math.floor(xy[0]-plan.box.left),Math.floor(xy[1]-plan.box.top),1,1).data[3];
      };
      assert(alpha([106.695,10.77])>200,'first road traffic visible');
      assert(alpha([106.705,10.78])>200,'second road traffic visible');
      assert(alpha([106.70,10.775])===0,'gap between roads remains transparent');
      assert(alpha([106.695,10.775])===0,'other streets remain transparent');
      const loaded=calls;updateTrafficRoute(lines);await tick();assert(calls===loaded,'same route must not reload');
      hold=true;updateTrafficRoute([[[106.69,10.79],[106.70,10.79]]]);await until(()=>pending.length>0);
      assert(!sources['tomtom-flow'],'old route overlay removed immediately');
      updateTrafficRoute([]);for(const resolve of pending)resolve();await tick();await tick();
      assert(!sources['tomtom-flow'],'late tiles must not restore a removed route');
      assert($('traffic-legend').classList.contains('hidden'),'legend hidden without route');
      $('traffic').click();assert($('traffic').getAttribute('aria-pressed')==='false','toggle off');
      destroyTraffic();assert(Object.keys(events).length===0,'map listeners removed');
      window.fetch=async()=>new Response('',{status:429});
      setupTraffic(map,true);updateTrafficRoute(lines);$('traffic').click();
      await until(()=>$('traffic').getAttribute('aria-pressed')==='false');
      assert(!sources['tomtom-flow']&&$('traffic-status').textContent.includes('TomTom'),'quota errors disable route traffic');
      destroyTraffic();
    });
    if(errors.length)throw Error(errors.join('\n'));
    console.log('Chrome route traffic: real canvas pixels on route only, gaps transparent, route changes, stale responses, toggle/quota/cleanup PASS');
  } finally {await browser.close();}
})().catch(error=>{console.error(error);process.exitCode=1;});
