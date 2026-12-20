// Diem den la rang buoc cuoi chuyen, khong nam trong danh sach diem ghe.
(() => {
  let marker=null,pinned=null;
  const manual=field.end_label,auto=$("destination-input"),autoStatus=$("destination-status");
  function showPin(end) {
    marker?.remove();marker=null;pinned=end;
    if(end&&goongReady){
      marker=new goongjs.Marker({element:destinationMarkerElement(end.label),anchor:"bottom"}).setLngLat([end.lng,end.lat]).addTo(goongMap);
      goongMap.flyTo({center:[end.lng,end.lat],zoom:15});
    }
  }
  window.clearTemporaryDestinationPin=point=>{
    if(pinned&&pinned.lat===point.lat&&pinned.lng===point.lng){marker?.remove();marker=null;pinned=null;}
  };
  const disarm=()=>{window.destinationMapPick=false;$("pick-destination").setAttribute("aria-pressed","false");};
  const arm=()=>{
    if(document.body.dataset.mode==="manual")window.setSetupTarget?.("destination");
    else {window.destinationMapPick=true;$("pick-destination").setAttribute("aria-pressed","true");autoStatus.textContent="Đang chọn điểm đến: bấm vị trí trên bản đồ.";}
  };
  manual.addEventListener("focus",arm);auto.addEventListener("focus",arm);
  field.start_label.addEventListener("focus",()=>window.setSetupTarget?.("origin"));
  originInput.addEventListener("focus",disarm);
  window.readManualDestination=()=>{
    const label=manual.value.trim(),lat=field.end_lat.value,lng=field.end_lng.value;
    if(!label&&!lat&&!lng)return null;
    if(!label||lat===""||lng==="")throw Error("Chọn điểm đến hoặc nhập đủ tên và tọa độ điểm đến.");
    const end={label,lat:Number(lat),lng:Number(lng)};
    if(!Number.isFinite(end.lat)||!Number.isFinite(end.lng)||Math.abs(end.lat)>90||Math.abs(end.lng)>180)throw Error("Tọa độ điểm đến không hợp lệ.");
    return end;
  };
  window.chooseDestination=(point,label)=>{
    if(!Number.isFinite(point.lat)||!Number.isFinite(point.lng)||Math.abs(point.lat)>90||Math.abs(point.lng)>180)return;
    const end={label:label||point.name||`Điểm đến (${point.lat.toFixed(5)}, ${point.lng.toFixed(5)})`,lat:point.lat,lng:point.lng};
    cancel.forEach(fn=>fn());
    if(document.body.dataset.mode==="manual"){
      if($("setup").hidden)return;
      manual.value=end.label;manual.setCustomValidity("");field.end_lat.value=end.lat;field.end_lng.value=end.lng;
      $("manual-destination-suggestions").hidden=true;window.previewSetupRoute?.();
    }else{
      selectedDestination=end;auto.value=end.label;auto.setCustomValidity("");
      $("destination-suggestions").hidden=true;autoStatus.textContent="Đã chọn điểm đến. Áp dụng cho yêu cầu tiếp theo.";
    }
    disarm();showPin(end);
  };
  window.syncDestinationPicker=end=>{
    auto.value=end?.label||"";auto.setCustomValidity("");selectedDestination=undefined;
    autoStatus.textContent=end?"Kết thúc tại: "+end.label:"Chưa chọn điểm đến riêng.";
    marker?.remove();marker=null;
  };
  window.loadManualDestination=end=>{
    manual.value=end?.label||"";field.end_lat.value=end?.lat??"";field.end_lng.value=end?.lng??"";manual.setCustomValidity("");
  };
  const cancel=[];
  function attach(input,results,isManual){
    let timer,version=0;
    const close=()=>{clearTimeout(timer);version++;results.hidden=true;};cancel.push(close);
    input.addEventListener("input",()=>{
      close();const text=input.value.trim(),token=version;
      if(!text){input.setCustomValidity("");if(isManual){field.end_lat.value=field.end_lng.value="";window.previewSetupRoute?.();}else{selectedDestination=null;autoStatus.textContent="Sẽ bỏ điểm đến ở yêu cầu tiếp theo.";}showPin(null);return;}
      input.setCustomValidity("Chọn một gợi ý hoặc chọn điểm đến trên bản đồ.");
      timer=setTimeout(async()=>{
        try{
          const center=goongReady?goongMap.getCenter():{lat:Number(field.start_lat.value),lng:Number(field.start_lng.value)};
          const reply=await api("suggest",{text,lat:center.lat,lng:center.lng});
          if(token!==version||(isManual&&($("setup").hidden||document.body.dataset.mode!=="manual")))return;
          results.replaceChildren();
          for(const point of reply.items){
            const b=document.createElement("button");b.type="button";b.textContent=point.name+(point.address?" · "+point.address:"");
            b.onclick=()=>{close();window.chooseDestination(point,point.name);};results.append(b);
          }
          if(!reply.items.length)results.textContent="Chưa tìm thấy. Thử tên đầy đủ hoặc chọn trên bản đồ.";
          results.hidden=false;
        }catch(error){if(token===version){results.textContent=error.message;results.hidden=false;}}
      },400);
    });
    input.addEventListener("keydown",e=>{
      if(e.key==="Escape")close();
      if(e.key==="Enter"&&!results.hidden){e.preventDefault();results.querySelector("button")?.click();}
      if(e.key==="ArrowDown"&&!results.hidden){e.preventDefault();results.querySelector("button")?.focus();}
    });
    document.addEventListener("click",e=>{if(e.target!==input&&!results.contains(e.target))close();});
  }
  attach(manual,$("manual-destination-suggestions"),true);attach(auto,$("destination-suggestions"),false);
  window.resetDestinationPicker=()=>{cancel.forEach(fn=>fn());marker?.remove();marker=null;pinned=null;disarm();};
  $("pick-manual-destination").onclick=()=>{window.setSetupTarget?.("destination");manual.focus();};
  $("pick-destination").onclick=arm;
  $("clear-manual-destination").onclick=()=>{window.resetDestinationPicker();window.loadManualDestination(null);showPin(null);window.previewSetupRoute?.();};
  $("clear-destination").onclick=()=>{window.resetDestinationPicker();selectedDestination=null;auto.value="";auto.setCustomValidity("");showPin(null);autoStatus.textContent="Sẽ bỏ điểm đến ở yêu cầu tiếp theo.";};
  for(const input of [field.end_lat,field.end_lng])input.addEventListener("input",()=>{manual.setCustomValidity("");window.previewSetupRoute?.();});
})();
