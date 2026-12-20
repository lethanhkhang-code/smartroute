// Dung SDK Goong that va bam ban do that; du lieu API mo phong, khoa trong.
const {chromium}=require(process.env.PLAYWRIGHT_MODULE||'playwright');
const path=require('node:path'),assert=require('node:assert/strict');
(async()=>{
  const browser=await chromium.launch({executablePath:process.env.CHROME_EXE||'C:/Program Files/Google/Chrome/Application/chrome.exe',headless:true,args:['--enable-unsafe-swiftshader']});
  try {
    const page=await browser.newPage({viewport:{width:1440,height:1000}});page.setDefaultTimeout(15000);
    const errors=[];page.on('pageerror',error=>errors.push(error.message));
    await page.route('http://sr-pin-test.local/**',route=>{
      const url=new URL(route.request().url()).pathname;
      if(url.startsWith('/api/')){
        const data=route.request().method()==='POST'?route.request().postDataJSON():{};
        const result=url.endsWith('/health')?{core_found:true,h2:true}:
          url.endsWith('/config')?{goong_maptiles_key:'test'}:
          url.endsWith('/manual-directions')?{route_geometry:data.points.map(p=>[p.lng,p.lat])}:
          {status:'OK',active:false,version:0,items:[]};
        return route.fulfill({json:result});
      }
      return route.fulfill({path:path.join(__dirname,'../web',url==='/'?'index.html':url.slice(1)),
        contentType:url.endsWith('.js')?'text/javascript':url.endsWith('.css')?'text/css':'text/html'});
    });
    await page.route('https://tiles.goong.io/**',route=>route.fulfill({json:{version:8,sources:{},layers:[{id:'bg',type:'background',paint:{'background-color':'white'}}]}}));
    await page.goto('http://sr-pin-test.local/');await page.waitForFunction(()=>goongReady&&!pending);
    await page.locator('#manual-start').click();
    const before=await page.evaluate(()=>[field.start_lat.value,field.start_lng.value]);
    // Chi focus o diem den, khong can bam nut chon rieng.
    await page.locator('[name=end_label]').focus();await page.locator('#map').click({position:{x:500,y:300}});
    await page.waitForFunction(()=>mapMarkers.some(m=>m.getElement().classList.contains('destination-pin')));
    const manual=await page.evaluate(()=>{
      const end=mapMarkers.find(m=>m.getElement().classList.contains('destination-pin'));
      return {start:[field.start_lat.value,field.start_lng.value],end:[Number(field.end_lat.value),Number(field.end_lng.value)],
        pin:[end.getLngLat().lat,end.getLngLat().lng],flags:document.querySelectorAll('.destination-pin').length,
        reusedStartClass:end.getElement().classList.contains('start-pin')};
    });
    assert.deepEqual(manual.start,before);assert.deepEqual(manual.pin,manual.end);assert.equal(manual.flags,1);assert.equal(manual.reusedStartClass,false);
    await page.locator('#cancel-trip').click();await page.locator('#auto-start').click();
    await page.evaluate(()=>chooseStart({lat:10.77,lng:106.69},'Start'));
    const origin=await page.evaluate(()=>({...selectedStart}));
    await page.locator('#destination-input').focus();await page.locator('#map').click({position:{x:540,y:340}});
    await page.waitForFunction(()=>selectedDestination?.label);
    assert.deepEqual(await page.evaluate(()=>({...selectedStart})),origin);
    assert.equal(await page.locator('.destination-pin').count(),1);
    assert.equal(await page.locator('.destination-flag').innerText(),'⚑');
    assert.equal(await page.locator('.destination-pin.start-pin').count(),0);
    await page.locator('#clear-destination').click();assert.equal(await page.locator('.destination-pin').count(),0);
    // Focus xuat phat phai chuyen lai muc tieu ghep dung toa do.
    await page.locator('#origin').focus();await page.locator('#map').click({position:{x:520,y:360}});
    assert.notDeepEqual(await page.evaluate(()=>({...selectedStart})),origin);
    assert.deepEqual(errors,[]);
    console.log('Real Goong/Chrome clicks: manual and auto END flag at correct coordinates, START unchanged, one flag, clear and switch back PASS');
  } finally {await browser.close();}
})().catch(error=>{console.error(error);process.exitCode=1;});
