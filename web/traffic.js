// Anh TomTom chi hien trong mat na duong di cua phuong an dang xem.
let activeTraffic=null,trafficLines=[];
function updateTrafficRoute(lines) {
  trafficLines=RouteTrafficGeometry.normalize(lines);
  activeTraffic?.setRoute(trafficLines);
}
function destroyTraffic() {
  activeTraffic?.destroy();activeTraffic=null;trafficLines=[];
  document.getElementById("traffic-panel").classList.add("hidden");
}
function setupTraffic(map,configured) {
  activeTraffic?.destroy();
  const id="tomtom-flow",button=$("traffic"),status=$("traffic-status"),legend=$("traffic-legend");
  let enabled=false,lines=trafficLines,key=JSON.stringify(lines),version=0,timer,controller,destroyed=false;
  $("traffic-panel").classList.remove("hidden");
  function clearLayer() {
    if(map.getLayer(id))map.removeLayer(id);
    if(map.getSource(id))map.removeSource(id);
    legend.classList.add("hidden");
  }
  function cancel(){version++;clearTimeout(timer);controller?.abort();}
  function disable(message="") {
    enabled=false;cancel();clearLayer();button.setAttribute("aria-pressed","false");status.textContent=message;
  }
  async function render() {
    cancel();if(!enabled||destroyed)return;
    const token=version;
    if(!lines.length){clearLayer();status.textContent="Chọn lộ trình có đường đi thực tế để xem giao thông trên tuyến.";return;}
    const plan=RouteTrafficGeometry.plan(lines,map.getBounds(),map.getZoom());
    if(!plan){clearLayer();status.textContent="Di chuyển bản đồ tới lộ trình để xem giao thông trên tuyến.";return;}
    controller=new AbortController();const signal=controller.signal;
    status.textContent="Đang tải giao thông trên tuyến…";
    const canvas=document.createElement("canvas");canvas.width=plan.w;canvas.height=plan.h;
    const context=canvas.getContext("2d");let next=0;
    try {
      const worker=async()=>{
        while(next<plan.tiles.length&&token===version) {
          const tile=plan.tiles[next++];
          const response=await fetch(`/api/v1/traffic/${tile.z}/${tile.x}/${tile.y}.png`,{signal});
          if(!response.ok){const error=new Error("traffic");error.status=response.status;throw error;}
          const bitmap=await createImageBitmap(await response.blob());
          try{if(token===version)context.drawImage(bitmap,tile.x*512-plan.box.left,tile.y*512-plan.box.top,512,512);}
          finally{bitmap.close();}
        }
      };
      await Promise.all(Array.from({length:Math.min(4,plan.tiles.length)},worker));
      if(token!==version||destroyed)return;
      RouteTrafficGeometry.mask(context,plan);clearLayer();
      map.addSource(id,{type:"canvas",canvas,coordinates:plan.coordinates,animate:false});
      // Nam tren net tuyen xanh de thay ro mau giao thong; ghim DOM van o tren.
      map.addLayer({id,type:"raster",source:id,paint:{"raster-opacity":0.98,"raster-fade-duration":0}});
      map.triggerRepaint();legend.classList.remove("hidden");
      status.textContent="Chỉ hiển thị giao thông dọc tuyến. Đoạn không màu có thể chưa có dữ liệu.";
    } catch(error) {
      if(token!==version||destroyed)return;
      disable(error.status===403?"Kiểm tra khóa và quyền TomTom Traffic API.":
        error.status===429?"TomTom đang giới hạn lượt tra cứu.":"Chưa tải được giao thông trên tuyến. Hãy thử lại sau.");
    }
  }
  function onMove(){if(enabled){cancel();timer=setTimeout(render,180);}}
  function onError(event){if(enabled&&event.sourceId===id)disable("Chưa hiển thị được giao thông trên tuyến.");}
  const api={
    setRoute(next) {
      const nextKey=JSON.stringify(next);
      if(nextKey===key){if(map.getLayer(id))map.moveLayer(id);return;}
      key=nextKey;lines=next;cancel();clearLayer();
      if(enabled)timer=setTimeout(render,0);
    },
    destroy(removed=false) {
      destroyed=true;enabled=false;cancel();
      if(!removed)clearLayer();else legend.classList.add("hidden");
      button.setAttribute("aria-pressed","false");status.textContent="";button.onclick=null;
      map.off("moveend",onMove);map.off("error",onError);map.off("remove",onRemove);
    }
  };
  function onRemove(){api.destroy(true);if(activeTraffic===api)activeTraffic=null;}
  button.setAttribute("aria-pressed","false");
  status.textContent="Bật để xem giao thông trên lộ trình đang chọn.";
  button.onclick=()=>{
    if(enabled)return disable();
    if(!configured)return disable("Thiếu TOMTOM_API_KEY trong .env. Lưu khóa và khởi động lại máy chủ.");
    enabled=true;button.setAttribute("aria-pressed","true");render();
  };
  map.on("moveend",onMove);map.on("error",onError);map.on("remove",onRemove);
  activeTraffic=api;
}
