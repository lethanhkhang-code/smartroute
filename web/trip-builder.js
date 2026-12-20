// Danh sach dang thiet lap chi o trinh duyet; tao ban nhap mot lan trong Core.
(() => {
  const host = $("trip-builder");
  let stops = [], target = "origin", searchTimer, routeTimer, searchVersion = 0, routeVersion = 0;
  let routeKey = "", routeRequest;
  const make = (tag, text, cls) => {
    const el = document.createElement(tag);
    if (text) el.textContent = text;
    if (cls) el.className = cls;
    return el;
  };
  const action = (text, fn) => {
    const b = make("button", text); b.type = "button"; b.onclick = fn; return b;
  };
  host.append(make("h3", "Các điểm muốn ghé"), make("p", "Tìm địa điểm để thêm vào danh sách. Đổi thứ tự bằng ↑ ↓; bản đồ cập nhật theo thứ tự bạn chọn."));
  const tools = make("div", null, "bar");
  const originButton = action("Ghim điểm xuất phát", () => setTarget("origin"));
  const destinationButton=action("Ghim điểm đến",()=>setTarget("destination"));
  const stopButton = action("+ Ghim điểm ghé trên bản đồ", () => setTarget("stop"));
  tools.append(originButton, stopButton, destinationButton); host.append(tools);
  const hint = make("p", "", "builder-hint"); host.append(hint);
  const searchBox = make("div", null, "bar");
  const searchInput = make("input"); searchInput.type = "search"; searchInput.placeholder = "Tìm quán, địa chỉ… ví dụ: Mì cay Naga Thủ Đức";
  searchInput.setAttribute("aria-label", "Tìm địa điểm để thêm vào lộ trình");
  const searchButton = action("Tìm địa điểm", () => search());
  searchBox.append(searchInput, searchButton); host.append(searchBox);
  const results = make("div", null, "builder-results"); results.setAttribute("aria-live", "polite"); host.append(results);
  const list = make("div"); host.append(list);
  const guidance = make("div", null, "builder-guidance"); guidance.setAttribute("aria-live", "polite"); host.append(guidance);
  window.showItineraryDirections=(route,req,places)=>{
    const box=$("itinerary-directions");box.replaceChildren(make("strong","Chỉ đường theo từng chặng"));
    const points=[{name:req.start_label,lat:req.start_lat,lng:req.start_lng},...places];
    places.forEach((p,i)=>{
      const leg=route.navigation?.[i],details=make("details");
      details.append(make("summary",`${i===0?"S":i} → ${i+1}: ${p.name}`));
      details.append(make("p",leg?.minutes!=null?`${leg.minutes} phút · ${(leg.meters/1000).toFixed(1)} km`:"Chưa có thông tin đường đi từ nhà cung cấp."));
      for(const text of leg?.instructions||[])details.append(make("p",text));
      const link=make("a","Mở chỉ đường chặng này ↗");link.target="_blank";link.rel="noopener noreferrer";
      link.href="https://www.google.com/maps/dir/?api=1&origin="+points[i].lat+","+points[i].lng+"&destination="+p.lat+","+p.lng+"&travelmode="+({WALK:"walking",CAR:"driving",MOTORBIKE:"two-wheeler"}[req.transport]||"driving");
      details.append(link);box.append(details);
    });
    if(!places.length)box.append(make("p","Thêm điểm ghé để xem đường đi."));
  };

  function setTarget(next) {
    target = next;
    $("pick-manual-destination").setAttribute("aria-pressed",String(next==="destination"));
    destinationButton.setAttribute("aria-pressed",String(next==="destination"));
    originButton.setAttribute("aria-pressed", String(next === "origin"));
    stopButton.setAttribute("aria-pressed", String(next === "stop"));
    hint.textContent = next === "stop" ? "Bấm trên bản đồ để thêm điểm ghé. Bạn có thể ghim nhiều điểm liên tiếp." : "Bấm trên bản đồ để đổi điểm xuất phát.";
    if(next==="destination")hint.textContent="Bấm bản đồ để chọn nơi kết thúc chuyến.";
    if (!goongReady) hint.textContent += " Bản đồ cần kết nối và khóa bản đồ; bạn vẫn có thể tìm dữ liệu đã lưu.";
  }
  window.setSetupTarget=setTarget;
  window.pickSetupPoint = point => {
    if(target==="destination")return window.chooseDestination?.(point,point.name);
    if (target === "stop") add(point);
    else window.chooseManualStart(point, point.name);
  };
  function add(point) {
    if (stops.length >= 20) return toast("Tối đa 20 điểm ghé.");
    const lat = Number(point.lat), lng = Number(point.lng);
    if (!Number.isFinite(lat) || !Number.isFinite(lng) || Math.abs(lat)>90 || Math.abs(lng)>180) return toast("Địa điểm chưa có tọa độ hợp lệ.");
    if (stops.some(p => (point.place_id && p.place_id === point.place_id) || (Math.abs(p.lat-lat)<0.000001 && Math.abs(p.lng-lng)<0.000001))) return toast("Điểm này đã có trong danh sách.");
    const name = point.name || `Điểm ghim ${stops.length+1} (${lat.toFixed(5)}, ${lng.toFixed(5)})`;
    stops.push({...point, name, lat, lng, id:"P"+crypto.randomUUID(), tag:"checkin", visit:30, note:"", hours:"UNKNOWN", price:null, windows:[]});
    render(); scheduleRoute();
  }
  function render() {
    list.replaceChildren(make("strong", `${stops.length}/20 điểm ghé`));
    stops.forEach((p,i) => {
      const row = make("div", null, "builder-stop");
      row.append(make("strong", `${i+1}. ${p.name}`), make("p", p.address || `${p.lat.toFixed(5)}, ${p.lng.toFixed(5)}`));
      const name=make("input");name.value=p.name;name.maxLength=150;name.required=true;
      name.setAttribute("aria-label","Tên điểm ghé "+(i+1));name.onchange=()=>{p.name=name.value.trim();};row.append(name);
      const tag=make("select");tag.setAttribute("aria-label","Loại địa điểm "+(i+1));
      for(const [value,label] of Object.entries({food:"Ăn uống",cafe:"Cà phê",checkin:"Chụp ảnh / ghé thăm",history:"Lịch sử",culture:"Văn hóa",nature:"Thiên nhiên",shopping:"Mua sắm",entertainment:"Giải trí"})){
        const option=make("option",label);option.value=value;tag.append(option);
      }
      tag.value=p.tag;tag.onchange=()=>{p.tag=tag.value;};row.append(tag);
      const controls = make("div", null, "bar");
      const move = delta => { [stops[i],stops[i+delta]]=[stops[i+delta],stops[i]]; render(); scheduleRoute(); };
      const up=action("↑",()=>move(-1)), down=action("↓",()=>move(1));
      up.setAttribute("aria-label", "Đưa điểm lên"); down.setAttribute("aria-label", "Đưa điểm xuống");
      up.disabled=i===0; down.disabled=i===stops.length-1;
      const visit=make("input"); visit.type="number"; visit.min="1"; visit.max="1440"; visit.value=p.visit;
      visit.setAttribute("aria-label", "Số phút ghé "+p.name);
      visit.oninput=()=>{p.visit=Number(visit.value);};
      const label=make("label","Ghé (phút)");label.append(visit);
      controls.append(up,down,action("Xem trên bản đồ",()=>{if(goongReady)goongMap.flyTo({center:[p.lng,p.lat],zoom:16});}),action("Xóa",()=>{stops.splice(i,1);render();scheduleRoute();}),label);
      row.append(controls);
      const note=make("textarea");note.rows=2;note.maxLength=2000;note.placeholder="Ghi chú cho điểm này…";note.value=p.note;
      note.setAttribute("aria-label", "Ghi chú "+p.name);note.oninput=()=>{p.note=note.value;};row.append(note);
      // Khong tu gan gio mo cua hay gia cho diem lay tu API.
      const hours=make("div",null,"bar");
      const known=make("input"); known.type="checkbox";known.checked=p.hours==="CURRENT";
      const hoursLabel=make("label");hoursLabel.append(known,document.createTextNode(" Tôi xác nhận giờ mở cửa"));
      const open=make("input"), close=make("input");
      open.type=close.type="time";open.value=p.open||"09:00";close.value=p.close||"22:00";
      open.setAttribute("aria-label","Giờ mở cửa "+p.name);close.setAttribute("aria-label","Giờ đóng cửa "+p.name);
      known.onchange=()=>{p.hours=known.checked?"CURRENT":"UNKNOWN";};
      open.oninput=()=>{p.open=open.value;};close.oninput=()=>{p.close=close.value;};
      const price=make("input");price.type="number";price.min="1";price.placeholder="Chi phí / người (nếu biết)";price.value=p.price??"";
      price.setAttribute("aria-label","Chi phí mỗi người "+p.name);price.oninput=()=>{p.price=price.value===""?null:Number(price.value);};
      hours.append(hoursLabel,open,close,price);
      const extra=make("details");extra.append(make("summary","Giờ mở cửa và chi phí (nếu biết)"),hours,make("small","Chưa biết giờ hoặc giá: lịch sẽ hiển thị cảnh báo để bạn kiểm tra."));row.append(extra);
      list.append(row);
    });
  }
  async function search() {
    clearTimeout(searchTimer);
    const token=++searchVersion, text=searchInput.value.trim();
    results.replaceChildren();if(!text)return;
    results.textContent="Đang tìm địa điểm…";
    try {
      const center=goongReady?goongMap.getCenter():{lat:Number(field.start_lat.value),lng:Number(field.start_lng.value)};
      const reply=await api("places",{text,lat:center.lat,lng:center.lng});
      if(token!==searchVersion || $("setup").hidden)return;
      results.replaceChildren(make("small",reply.source==="Trie"?"Địa điểm đã tra / đã lưu":"Kết quả tìm địa điểm"));
      for(const p of reply.items){
        const row=make("div",null,"builder-result");row.append(make("strong",p.name),make("p",p.address||""));
        const valid=Number.isFinite(p.lat)&&Number.isFinite(p.lng);
        const button=action("+ Thêm vào lộ trình",()=>add(p));button.disabled=!valid;
        row.append(button);if(!valid)row.append(make("small","Liên kết này chưa có tọa độ để lập tuyến."));results.append(row);
      }
      if(!reply.items.length)results.append(make("p","Chưa có kết quả. Thử tên đầy đủ và khu vực, hoặc ghim trực tiếp trên bản đồ."));
    } catch(e) {if(token===searchVersion)results.textContent=e.message;}
  }
  searchInput.oninput=()=>{clearTimeout(searchTimer);searchVersion++;searchTimer=setTimeout(search,400);};
  searchInput.onkeydown=e=>{if(e.key==="Enter"){e.preventDefault();search();}};
  function scheduleRoute(){clearTimeout(routeTimer);routeVersion++;routeTimer=setTimeout(preview,500);}
  window.previewSetupRoute=scheduleRoute;
  async function preview(){
    if($("setup").hidden || document.body.dataset.mode!=="manual")return;
    const token=++routeVersion;
    const req={start_lat:Number(field.start_lat.value),start_lng:Number(field.start_lng.value),start_label:field.start_label.value,transport:field.transport.value};
    let destination=null;
    try{destination=window.readManualDestination?.();}catch{}
    req.destination=destination;
    const plotted=destination?[...stops,{...destination,id:"END",name:destination.label,isDestination:true}]:[...stops];
    const route={status:"OK",preview:true,stops:plotted,request:req,loadingPath:plotted.length>0};
    window.manualRoute=route;drawOnGoongMap(req,route);
    if(!plotted.length){guidance.textContent="Thêm điểm ghé để xem tuyến đường.";return;}
    const payload={transport:req.transport,navigation:true,points:[{lat:req.start_lat,lng:req.start_lng},...plotted.map(p=>({lat:p.lat,lng:p.lng}))]};
    const key=JSON.stringify(payload);guidance.textContent="Đang tính đường theo phương tiện và thứ tự điểm ghé…";
    try{
      if(key!==routeKey || !routeRequest){routeKey=key;routeRequest=api("manual-directions",payload);}
      const reply=await routeRequest;
      if(token!==routeVersion || $("setup").hidden || document.body.dataset.mode!=="manual")return;
      Object.assign(route,reply,{loadingPath:false});
      guidance.replaceChildren(make("strong","Đường đi dự kiến"));
      const points=[{name:field.start_label.value,lat:req.start_lat,lng:req.start_lng},...plotted];
      for(let i=0;i<plotted.length;i++){
        const leg=reply.navigation?.[i];
        const box=make("details"),heading=make("summary",`${i===0?"S":i} → ${i+1}: ${points[i].name} → ${points[i+1].name}`);
        box.append(heading);
        box.append(make("p",leg?.minutes!=null?`${leg.minutes} phút · ${(leg.meters/1000).toFixed(1)} km`:"Chưa có thời gian và khoảng cách từ nhà cung cấp."));
        for(const instruction of leg?.instructions||[])box.append(make("p",instruction));
        const link=make("a","Mở chỉ đường chặng này ↗");link.target="_blank";link.rel="noopener noreferrer";
        const mode={WALK:"walking",CAR:"driving",MOTORBIKE:"two-wheeler"}[req.transport];
        link.href="https://www.google.com/maps/dir/?api=1&origin="+points[i].lat+","+points[i].lng+"&destination="+points[i+1].lat+","+points[i+1].lng+"&travelmode="+mode;
        box.append(link);guidance.append(box);
      }
      if(!reply.route_geometry?.length)guidance.append(make("p","Chặng thiếu đường phố được vẽ nét đứt minh họa. Cần API bản đồ để lấy đường đi thật."));
      drawOnGoongMap(req,route);
    }catch(e){
      if(token!==routeVersion)return;
      routeRequest=null;route.loadingPath=false;
      guidance.textContent="Chưa lấy được đường đi: "+e.message;
      if(!$("setup").hidden && document.body.dataset.mode==="manual")drawOnGoongMap(req,route);
    }
  }
  window.resetSetupStops=edit=>{
    searchVersion++;routeVersion++;clearTimeout(searchTimer);clearTimeout(routeTimer);
    host.hidden=edit;stops=edit?state.draft.stops.filter(s=>s.place).map(s=>({...s.place,visit:s.visit_minutes,note:s.note||""})):[];
    results.replaceChildren();searchInput.value="";
    if(!edit){setTarget("origin");render();}
    scheduleRoute();
  };
  window.readSetupStops=()=>{
    if(field.demo.checked && stops.length)throw Error("Bỏ chọn dữ liệu mô phỏng để dùng các địa điểm bạn đã thêm.");
    const places=stops.map(p=>{
      if(!Number.isInteger(p.visit)||p.visit<1||p.visit>1440)throw Error("Thời gian ghé phải từ 1 đến 1440 phút.");
      if(p.price!=null&&(!Number.isSafeInteger(p.price)||p.price<=0))throw Error("Chi phí phải là số nguyên dương.");
      const open=minute(p.open||"09:00"),close=minute(p.close||"22:00")||1440;
      if(p.hours==="CURRENT"&&close<=open)throw Error("Giờ đóng cửa phải sau giờ mở cửa trong ngày.");
      if(!p.name.trim())throw Error("Tên điểm ghé không được để trống.");
      return {id:p.id,name:p.name,lat:p.lat,lng:p.lng,tags:[p.tag],rating:null,visit_minutes:p.visit,
        price:p.price==null?null:{min:p.price,expected:p.price,max:p.price,source:"USER_ESTIMATE",checked_on:""},
        hours_source:p.hours,windows:p.hours==="CURRENT"?[[open,close]]:[]};
    });
    return {places,stops:stops.map(p=>({id:p.id,visit_minutes:p.visit,estimate:null,meal:"",note:p.note}))};
  };
  for(const control of [field.start_lat,field.start_lng,field.transport])control.addEventListener("change",scheduleRoute);
  window.addEventListener("beforeunload",event=>{if(!$("setup").hidden&&stops.length){event.preventDefault();event.returnValue="";}});
})();
