// Hinh hoc mat na anh giao thong: chi giu dai hep doc cac chang duong that.
const RouteTrafficGeometry = (() => {
  const tileSize=512, maxSize=2048;
  function normalize(lines) {
    const result=[];
    for(const line of lines||[]) {
      if(!Array.isArray(line))continue;
      let part=[];
      const flush=()=>{if(part.length>1)result.push(part);part=[];};
      for(const point of line) {
        if(!Array.isArray(point)||!Number.isFinite(point[0])||!Number.isFinite(point[1])||
          Math.abs(point[0])>180||Math.abs(point[1])>85.05112878){flush();continue;}
        if(!part.length||point[0]!==part[part.length-1][0]||point[1]!==part[part.length-1][1])
          part.push([point[0],point[1]]);
      }
      flush();
    }
    return result;
  }
  function project(point,zoom) {
    const world=tileSize*2**zoom,sin=Math.sin(point[1]*Math.PI/180);
    return [(point[0]+180)/360*world,(0.5-Math.log((1+sin)/(1-sin))/(4*Math.PI))*world];
  }
  function unproject(x,y,zoom) {
    const world=tileSize*2**zoom;
    return [x/world*360-180,Math.atan(Math.sinh(Math.PI*(1-2*y/world)))*180/Math.PI];
  }
  // Cat chang voi khung nhin truoc khi liet ke o, ca khi hai dau o ngoai khung.
  function clip(a,b,box) {
    const dx=b[0]-a[0],dy=b[1]-a[1];let low=0,high=1;
    const p=[-dx,dx,-dy,dy],q=[a[0]-box.left,box.right-a[0],a[1]-box.top,box.bottom-a[1]];
    for(let i=0;i<4;i++) {
      if(p[i]===0){if(q[i]<0)return null;continue;}
      const t=q[i]/p[i];
      if(p[i]<0)low=Math.max(low,t);else high=Math.min(high,t);
      if(low>high)return null;
    }
    return [[a[0]+low*dx,a[1]+low*dy],[a[0]+high*dx,a[1]+high*dy]];
  }
  function plan(lines,bounds,mapZoom) {
    if(!lines.length||!Number.isFinite(mapZoom))return null;
    for(let zoom=Math.min(22,Math.max(0,Math.floor(mapZoom)));zoom>=0;zoom--) {
      const north=Math.min(85.05112878,bounds.getNorth()),south=Math.max(-85.05112878,bounds.getSouth());
      const west=Math.max(-180,bounds.getWest()),east=Math.min(180,bounds.getEast());
      if(![north,south,west,east].every(Number.isFinite)||east<=west||north<=south)return null;
      const nw=project([west,north],zoom),se=project([east,south],zoom);
      const pixels=lines.map(line=>line.map(p=>project(p,zoom)));
      let minX=Infinity,minY=Infinity,maxX=-Infinity,maxY=-Infinity;
      for(const line of pixels)for(const [x,y] of line) {
        minX=Math.min(minX,x);minY=Math.min(minY,y);maxX=Math.max(maxX,x);maxY=Math.max(maxY,y);
      }
      const width=Math.max(1,10*2**(zoom-mapZoom)),pad=width/2+2;
      const box={left:Math.floor(Math.max(nw[0],minX-pad)),top:Math.floor(Math.max(nw[1],minY-pad)),
        right:Math.ceil(Math.min(se[0],maxX+pad)),bottom:Math.ceil(Math.min(se[1],maxY+pad))};
      const w=box.right-box.left,h=box.bottom-box.top;
      if(w<=0||h<=0)return null;
      if(w>maxSize||h>maxSize)continue;
      const tiles=new Map(),count=2**zoom;
      const add=(x,y)=>{
        if(x<0||y<0||x>=count||y>=count||(x+1)*512<box.left||x*512>box.right||
          (y+1)*512<box.top||y*512>box.bottom)return;
        tiles.set(x+"/"+y,{x,y,z:zoom});
      };
      const expanded={left:box.left-pad,right:box.right+pad,top:box.top-pad,bottom:box.bottom+pad};
      for(const line of pixels)for(let i=1;i<line.length;i++) {
        const segment=clip(line[i-1],line[i],expanded);if(!segment)continue;
        const [a,b]=segment,steps=Math.max(1,Math.ceil(Math.max(Math.abs(b[0]-a[0]),Math.abs(b[1]-a[1]))/128));
        for(let k=0;k<=steps;k++) {
          const x=Math.floor((a[0]+(b[0]-a[0])*k/steps)/512);
          const y=Math.floor((a[1]+(b[1]-a[1])*k/steps)/512);
          for(let dx=-1;dx<=1;dx++)for(let dy=-1;dy<=1;dy++) {
            const tx=x+dx,ty=y+dy;
            if(clip(a,b,{left:tx*512-pad,right:(tx+1)*512+pad,top:ty*512-pad,bottom:(ty+1)*512+pad}))add(tx,ty);
          }
        }
      }
      if(!tiles.size)return null;
      return {box,width,pixels,tiles:[...tiles.values()],zoom,w,h,coordinates:[
        unproject(box.left,box.top,zoom),unproject(box.right,box.top,zoom),
        unproject(box.right,box.bottom,zoom),unproject(box.left,box.bottom,zoom)]};
    }
    return null;
  }
  function mask(context,plan) {
    context.globalCompositeOperation="destination-in";
    context.lineWidth=plan.width;context.lineCap="round";context.lineJoin="round";context.strokeStyle="#fff";
    // Mot lan stroke cho tat ca chang de lay hop mat na, khong giao tung chang.
    context.beginPath();
    for(const line of plan.pixels)
      line.forEach(([x,y],i)=>context[i?"lineTo":"moveTo"](x-plan.box.left,y-plan.box.top));
    context.stroke();context.globalCompositeOperation="source-over";
  }
  return {normalize,project,unproject,clip,plan,mask};
})();
if(typeof module!=="undefined")module.exports=RouteTrafficGeometry;
