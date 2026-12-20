// Chi giu phan hoi gan nhat de ve. Hai stack nam trong ItineraryEditor.
let state = {}, version, pending=false, replacing=null, editingTrip=false, timer;
const form=$("trip"), field=form.elements;
const money=v=>v==null?"Chưa rõ":v.toLocaleString("vi-VN")+" đ";
const clock=v=>v==null?"—":String(Math.floor(v/60)).padStart(2,"0")+":"+String(v%60).padStart(2,"0");
const minute=s=>Number(s.slice(0,2))*60+Number(s.slice(3));
const issues={MISSING_PLACE:"Thiếu điểm",MISSING_TRAVEL:"Thiếu phút di chuyển",NO_ROUTE:"Không có đường",UNKNOWN_HOURS:"Chưa rõ giờ mở",CLOSED:"Đóng cửa hoặc không đủ giờ ghé",LONG_WAIT:"Chờ quá lâu",LATE:"Trễ hạn",UNKNOWN_PRICE:"Chưa rõ giá",OVER_BUDGET:"Vượt ngân sách"};
const explain=r=>(r.issues||[]).map(x=>issues[x]||x).join(" · ");
function node(tag,text,cls){
  const el=document.createElement(tag);
  if(text!=null)el.textContent=text;
  if(cls)el.className=cls;
  return el;
}
function button(text,action){
  const b=node("button",text);
  b.type="button";
  b.onclick=()=>task(action);
  return b;
}
function toast(msg){
  clearTimeout(timer);
  $("notice").textContent=msg;
  $("notice").hidden=false;
  timer=setTimeout(()=>$("notice").hidden=true,5200);
}
async function task(fn){
  if(pending||busy)return;
  pending=true;
  let wait=setTimeout(()=>toast("Đang xử lý…"),350);
  try { await fn(); }
  catch(e){
    $("shelf").close();
    $("admin").close();
    toast(e instanceof TypeError?"Mất kết nối. Hãy kiểm tra lại phiên trước khi lưu.":e.message);
  } finally {
    clearTimeout(wait);
    if($("notice").textContent==="Đang xử lý…")$("notice").hidden=true;
    pending=false;
  }
}
async function send(op,values={}){
  const r=await api("manual",{op,version,...values});
  version=r.version;
  return r;
}
function ask(title,fields=[],description=""){
  const box=$("question"), area=$("fields");
  $("question-title").textContent=title;
  area.replaceChildren();
  if(description)area.append(node("p",description));
  const inputs={};
  for(const [key,label,value,type="number",min=0,optional=false] of fields){
    const input=node("input"), row=node("label",label);
    input.type=type; input.name=key; input.value=value??""; input.required=!optional;
    if(type==="number"){input.min=min;input.step=key==="lat"||key==="lng"||key==="rating"?"any":"1";}
    row.append(input);area.append(row);inputs[key]=input;
  }
  $("cancel").onclick=()=>box.close("cancel");
  box.returnValue="";
  box.showModal();
  return new Promise(resolve=>box.onclose=()=>{
    if(box.returnValue!=="yes")return resolve(null);
    const values={};
    for(const [k,input] of Object.entries(inputs))
      values[k]=input.value===""?null:input.type==="number"?Number(input.value):input.value;
    resolve(values);
  });
}
function mode(name){
  if(name!=="auto")hidePlaces();
  window.resetManualOrigin?.();
  window.resetDestinationPicker?.();
  if(document.body.dataset.mode!==name)clearGoongOverlays();
  document.body.dataset.mode=name;
  if(name==="home")updateTrafficRoute([]);
  $("catalog").hidden=true;
  $("resume").hidden=!state.active;
  goongMap?.resize();
  if(name==="auto" && currentRoute)drawOnGoongMap(currentRoute.request,currentRoute);
  if(name==="home")window.scrollTo(0,0);
}
async function canLeave(){
  return !state.dirty || await ask("Rời lịch chưa lưu?",[],"Lịch vẫn mở đến khi bạn tạo hoặc mở lịch khác.");
}
async function discard(){
  return !state.dirty || !!await ask("Bỏ thay đổi chưa lưu?",[],"Mở lịch khác sẽ xóa các thay đổi chưa lưu và lịch sử hoàn tác hiện tại.");
}
function setup(edit){
  mode("manual"); editingTrip=edit;
  $("setup").hidden=false;$("itinerary").hidden=true;
  $("demo-label").hidden=edit;
  $("create").textContent=edit?"Cập nhật chuyến đi":"Tạo lịch trình";
  if(edit){
    field.note.value=state.draft.trip.note||"";
    for(const [k,v] of Object.entries(state.draft.trip))
      if(field[k])field[k].value=["departure","deadline"].includes(k)?clock(v%1440):v??"";
  }else{
    form.reset();
    field.date.value=new Date().toLocaleDateString("sv-SE");
  }
  window.resetManualOrigin?.();
  window.loadManualDestination?.(edit?state.draft.trip.destination:null);
  window.resetSetupStops?.(edit);
  $("manual").scrollTop=0;
}
form.onsubmit=e=>{
  e.preventDefault();
  task(async()=>{
    const trip=Object.fromEntries(new FormData(form));
    delete trip.demo;
    trip.destination=window.readManualDestination?.()||null;
    for(const key of ["end_label","end_lat","end_lng"])delete trip[key];
    for(const key of ["party_size","budget","max_wait_minutes","start_lat","start_lng"])
      trip[key]=trip[key]===""?null:Number(trip[key]);
    if(!Number.isSafeInteger(trip.budget??0))throw Error("Ngân sách vượt mức nhập chính xác trên Web.");
    trip.departure=minute(trip.departure);
    trip.deadline=minute(trip.deadline)||1440;
    if(editingTrip)render(await send("edit",{action:"SET_TRIP",trip}));
    else if(await discard()){
      const selected=window.readSetupStops?.() || {stops:[],places:[]};
      render(await send("draft.create",{trip,...selected,demo:field.demo.checked,discard:true}));
    }
  });
};
let manualPathKey = "";
let manualPathRequest = null;

async function drawManual(){
  const req = state.draft.trip;
  const stops = state.draft.stops.filter(stop => stop.place).map(stop => stop.place);
  if(req.destination)stops.push({...req.destination,id:"END",name:req.destination.label,isDestination:true});
  const route = {status:"OK", request:req, stops};
  window.manualRoute = route;
  $("empty-map").classList.add("hidden");
  const canRoute = stops.length && state.draft.stops.every(s=>s.place) &&
    !state.origin?.demo && ["MOTORBIKE","CAR","WALK"].includes(req.transport);
  if(!canRoute){
    drawOnGoongMap(req,route);
    if(!goongMap)$("map-caption").textContent="Sơ đồ thứ tự ghé · S là điểm xuất phát";
    return;
  }

  // Dung lai ket qua khi chi thay thoi gian, gia hoac kich thuoc cua so.
  const points = [{lat:req.start_lat,lng:req.start_lng}];
  for(const place of stops)points.push({lat:place.lat,lng:place.lng});
  const payload = {transport:req.transport,navigation:true,points};
  const key = JSON.stringify(payload);
  if(key !== manualPathKey || !manualPathRequest){
    manualPathKey = key;
    manualPathRequest = api("manual-directions",payload);
  }
  route.loadingPath = true;
  drawOnGoongMap(req,route);
  try{
    const result = await manualPathRequest;
    route.route_geometry = result.route_geometry;
    route.route_segments = result.route_segments;
    route.navigation = result.navigation;
  }catch{
    route.route_geometry = [];
  }
  // Bo qua tuyen cu neu nguoi dung vua thay diem hoac doi thu tu.
  if(window.manualRoute !== route)return;
  window.showItineraryDirections?.(route,req,stops);
  if(!route.route_geometry?.length)manualPathRequest = null;
  route.loadingPath = false;
  if(document.body.dataset.mode === "manual")drawOnGoongMap(req,route);
}
function badge(r){return node("span",r.verdict,"state "+r.verdict)}
function render(data){
  state=data;
  mode("manual");
  $("setup").hidden=true;$("itinerary").hidden=false;
  const {trip,stops}=data.draft,r=data.report,summary=$("summary");
  summary.replaceChildren(node("h2",trip.title),node("p",trip.date+" · "+trip.start_label+" · "+clock(trip.departure)+" – "+clock(trip.deadline)+" · "+trip.party_size+" người"));
  summary.append(badge(r),node("p",explain(r)),node("strong","Đã biết "+money(r.known_cost)+(trip.budget!=null?" / "+money(trip.budget):"")));
  summary.append(node("p",r.unknown_count+" điểm chưa rõ giá · Kết thúc "+clock(r.finish)+(r.finish!=null?" · "+(r.finish-trip.departure)+" phút":"")));
  if(trip.note)summary.append(node("p",trip.note,"trip-note"));
  if(data.origin?.demo)summary.append(node("p","Mô phỏng · Địa điểm, giá và chặng mẫu"));
  if(data.source_route_id)summary.append(node("p","Gợi ý ban đầu: "+data.origin?.total_min+" phút. Khi chỉnh, lịch chỉ kiểm tra giờ mở cửa và giá dự kiến, không bắt buộc chờ đến khung bữa ăn."));
  if(trip.destination){
    summary.append(node("p","Điểm đến: "+trip.destination.label+" · Đến lúc "+clock(r.destination_arrival)));
    summary.append(button("Nhập phút đi tới điểm đến",async()=>{
      const v=await ask("Chặng cuối",[["minutes","Số phút",null]]);
      if(v)render(await send("legs.upsert",{manual:true,legs:[{from:stops.length?stops[stops.length-1].id:"START",to:"END",status:"OK",...v}]}));
    }));
  }
  summary.append(node("small",data.draft_id+" · Phiên bản "+data.revision+(data.dirty?" · Chưa lưu":" · Đã lưu")));
  $("undo").disabled=!state.can_undo;$("redo").disabled=!state.can_redo;
  $("manage-catalog").hidden=!!data.origin?.demo || !!data.source_route_id;
  $("add").disabled=stops.length>=20;
  const list=$("sequence");list.replaceChildren();
  stops.forEach((s,i)=>{
    const row=r.rows[i],el=node("div",null,"item"),buttons=node("div",null,"bar");
    el.draggable=true;
    el.ondragstart=e=>e.dataTransfer.setData("application/x-stop",String(i));
    el.ondragover=e=>e.preventDefault();
    el.ondrop=e=>{
      e.preventDefault();
      const from=e.dataTransfer.getData("application/x-stop");
      if(from!=="")task(()=>edit("MOVE",Number(from),{to:i}));
    };
    let prev=i?r.rows[i-1].finish:trip.departure;
    const travel=row.arrival!=null&&prev!=null?row.arrival-prev:null;
    el.append(node("strong",(i+1)+". "+(s.place?.name||s.id)),node("p","Đi "+(travel??"—")+" phút · Đến "+clock(row.arrival)+" · Chờ "+(row.wait??"—")+" phút"),
      node("p","Ghé "+clock(row.begin)+" – "+clock(row.finish)+" · "+s.visit_minutes+" phút · Nhóm "+money(row.group_cost)),node("p",explain(row)));
    if(s.note)el.append(node("p",s.note,"trip-note"));
    buttons.append(button("Ghi chú",async()=>{
      const v=await ask("Ghi chú điểm ghé",[["note","Nội dung",s.note||"","text",0,true]]);
      if(v)await edit("SET_NOTE",i,{note:v.note||""});
    }));
    const up=button("↑",()=>edit("MOVE",i,{to:i-1})),down=button("↓",()=>edit("MOVE",i,{to:i+1}));
    up.disabled=!i; down.disabled=i===stops.length-1;
    buttons.append(up,down,button("Thời lượng",async()=>{
      const v=await ask("Thời gian ghé",[["visit_minutes","Số phút",s.visit_minutes,"number",1]]);
      if(v)await edit("SET_VISIT",i,v);
    }),button("Giá",async()=>{
      const v=await ask("Giá mỗi người",[["estimate","Để trống để dùng giá gốc",s.estimate,"number",1,true]],"Giá gốc: "+money(s.place?.price?.expected));
      if(v)await edit("SET_PRICE",i,v);
    }),button("Thay thế",()=>openSearch(i)),button("Xóa",()=>edit("REMOVE",i)));
    const from=i?stops[i-1].id:"START";
    buttons.append(button("Nhập chặng",async()=>{
      const v=await ask("Thời gian đi tới điểm "+(i+1),[["minutes","Số phút",travel]]);
      if(v)render(await send("legs.upsert",{manual:true,legs:[{from,to:s.id,status:"OK",...v}]}));
    }));
    el.append(buttons);list.append(el);
  });
  drawManual();
}
async function edit(action,index,rest={}){render(await send("edit",{action,index,...rest}))}
async function saveTrip(){
  if(!await ask("Lưu lịch trình?",[],state.draft.trip.title+" · "+state.report.verdict+" "+explain(state.report)))return;
  render(await send("draft.save",{revision:state.revision,confirmed:true,draft_id:state.draft_id}));
  toast(state.status==="ALREADY_SAVED"?"Lịch đã được lưu trước đó.":"Đã lưu "+state.draft_id);
}
function openSearch(i){
  replacing=i;
  $("catalog").hidden=false;
  $("term").value="";
  $("select-title").textContent=i==null?"Thêm địa điểm":"Thay điểm "+(i+1);
  $("category").value=i==null?"":state.draft.stops[i].place?.tags[0]||"food";
  $("category").options[0].disabled=i!=null;
  $("by-time").hidden=i==null;
  $("new-place").hidden=!!state.origin?.demo;
  $("online").hidden=!!state.origin?.demo;
  $("pin-itinerary").hidden=!!state.origin?.demo;
  window.itineraryMapPick=false;
  $("region").disabled=!goongReady;
  $("region").checked=goongReady;
  $("matches").replaceChildren();
  $("catalog").scrollTop=0;
  return search();
}
function delta(a,b,unit){return a==null||b==null?"—":(a>b?"+":"")+(a-b).toLocaleString("vi-VN")+unit}
function placeDetails(p){
  const hours=p.hours_source==="UNKNOWN"?"Chưa rõ giờ":p.windows.map(w=>clock(w[0])+"–"+clock(w[1])).join(", ")||"Đóng cửa";
  return "★ "+(p.rating??"—")+" · "+money(p.price?.expected)+" / người · "+hours;
}
function refreshManualRegion(){
  if($("catalog").hidden || !$("region").checked || pending)return;
  task(search);
}
async function search(){
  const index=replacing;
  let bounds=[-90,-180,90,180];
  if($("region").checked&&goongReady){
    const b=goongMap.getBounds();
    bounds=[b.getSouth(),b.getWest(),b.getNorth(),b.getEast()];
  }
  const rank=$("rank").value,k=Number($("limit").value);
  const params={rank,k,bounds,exclude_selected:true,text:$("term").value.trim()};
  if($("category").value)params.tag=$("category").value;
  const result=index==null?await send("place.top",params):await send("alternatives",{...params,index,mode:"TOP",order:$("travel-order").checked?"TRAVEL_ASC":rank});
  if($("catalog").hidden)return;
  if($("region").checked && goongReady){
    const b=goongMap.getBounds();
    const now=[b.getSouth(),b.getWest(),b.getNorth(),b.getEast()];
    if(now.some((value,i)=>value!==bounds[i]))return search();
  }
  const options=result.options||result.places?.map(place=>({place}))||[];
  const list=$("matches");
  list.replaceChildren(node("p",options.length?"Top "+k+" trong vùng · "+options.length+" kết quả":"Không có kết quả trong danh mục với bộ lọc hiện tại."));
  if(!options.length && params.text && !$("online").hidden){
    await lookupOnlinePlaces();
    return;
  }
  for(const {place:p,preview:r} of options){
    const el=node("div",null,"item");
    el.append(node("strong",p.name),node("p",placeDetails(p)));
    let desc="";
    if(r){
      const prev=index?r.rows[index-1].finish:state.draft.trip.departure;
      const arrival=r.rows[index].arrival;
      const diff=r.unknown_count||state.report.unknown_count?"chưa đủ giá":delta(r.known_cost,state.report.known_cost," đ");
      desc="Đi tới: "+(arrival==null||prev==null?"chưa có":(arrival-prev)+" phút")+" · Đã biết "+money(r.known_cost)+" ("+diff+") · Kết thúc "+clock(r.finish)+" ("+delta(r.finish,state.report.finish," phút")+") "+explain(r);
      el.append(badge(r),node("p",desc));
    }
    const controls=node("div",null,"bar");
    controls.append(button(r?"Xem trước":"Thêm",async()=>{
      const old=state.draft.stops[index];
      if(r && !await ask("Thay bằng "+p.name+"?",[],desc+"\nGiữ "+old.visit_minutes+" phút ghé, bỏ giá tự nhập và nhãn bữa cũ."))return;
      const stop={id:p.id,visit_minutes:old?.visit_minutes??p.visit_minutes,estimate:null,meal:""};
      await edit(r?"REPLACE":"ADD",r?index:state.draft.stops.length,{stop});
    }));
    if(!state.origin?.demo)controls.append(button("Đánh dấu",async()=>{await api("bookmark",{item:p,save:true});toast("Đã đánh dấu")}));
    el.append(controls); list.append(el);
  }
}
async function addPlace(point={}, replaceIndex=null){
  const previousStop=replaceIndex==null?null:state.draft.stops[replaceIndex];
  const title=previousStop?"Thay điểm "+(replaceIndex+1):"Nhập địa điểm";
  const visit = point.visit || {};
  const slots = visit.windows?.length ? visit.windows : [[null,null]];
  const hours = [];
  for(const [i,slot] of slots.entries()){
    const suffix = i ? String(i+1) : "";
    hours.push(["open"+suffix,"Mở cửa "+suffix,slot[0]==null?null:clock(slot[0]),"time",0,true]);
    hours.push(["close"+suffix,"Đóng cửa "+suffix,slot[1]==null?null:clock(slot[1]%1440),"time",0,true]);
  }
  const notes = ["Lưu vào danh mục cá nhân theo loại đang chọn (mặc định ăn uống)."];
  if(visit.source)notes.push("Giờ ngày "+state.draft.trip.date+" theo "+visit.source+".");
  if(visit.note)notes.push(visit.note);
  notes.push("Kiểm tra trước khi lưu. Để trống giờ hoặc giá nếu chưa rõ.");
  const v=await ask(title,[
    ["name","Tên",point.name||$("term").value,"text"],["visit_minutes","Ghé (phút)",previousStop?.visit_minutes??30,"number",1],
    ["lat","Vĩ độ",point.lat??field.start_lat.value,"number",-90],["lng","Kinh độ",point.lng??field.start_lng.value,"number",-180],
    ...hours,
    ["price","Ước tính (đ/người)",visit.price??null,"number",visit.price===0?0:1,true],["rating","Đánh giá (0–5)",null,"number",0,true]],
    notes.join(" "));
  if(!v)return;
  const windows = [];
  for(let i=0;i<slots.length;i++){
    const suffix = i ? String(i+1) : "";
    const open = v["open"+suffix];
    const close = v["close"+suffix];
    if(!!open!==!!close)throw Error("Nhập đủ cả giờ mở và đóng cửa.");
    if(open)windows.push([minute(open),minute(close)||1440]);
  }
  const place={id:"P"+crypto.randomUUID(),name:v.name,visit_minutes:v.visit_minutes,lat:v.lat,lng:v.lng,tags:[$("category").value||"food"],rating:v.rating,
    price:v.price==null?null:{min:v.price,expected:v.price,max:v.price,source:v.price===visit.price&&visit.price===0?"VERIFIED":"USER_ESTIMATE",checked_on:""},
    hours_source:windows.length?"CURRENT":"UNKNOWN",windows};
  state=await send("place.add",{place});
  $("term").value=v.name;
  if(previousStop){
    const stop={id:place.id,visit_minutes:place.visit_minutes,estimate:null,meal:""};
    await edit("REPLACE",replaceIndex,{stop});
    $("catalog").hidden=true;
    return;
  }
  await edit("ADD",state.draft.stops.length,{stop:{id:place.id,visit_minutes:place.visit_minutes,estimate:null,meal:""}});
  $("catalog").hidden=true;
}
async function showPoint(id){
  const {place}=await send("place.get",{id});
  toast(place.name+" · "+placeDetails(place));
}
async function managePage(page=1){
  const id=$("admin-id").value.trim();
  const bounds=["south","west","north","east"].map(key=>Number($(key).value));
  const result=id ? await send("place.get",{id}) : await send("place.range",{bounds,page});
  const rows=id ? [result.place] : result.places||[];
  const list=$("admin-results");
  list.replaceChildren(node("p",id?"Theo mã":result.total+" địa điểm · Trang "+page));
  for(const place of rows){
    const row=node("div",null,"item");
    const bar=node("div",null,"bar");
    row.append(node("strong",place.name),node("p",place.id),node("p",place.lat+", "+place.lng),node("p",placeDetails(place)),bar);
    async function change(fields){
      const next={...place,...fields};
      render(await send("place.update",{id:place.id,place:next}));
      await managePage(page);
    }
    bar.append(button("Tọa độ",async()=>{
      const pos=await ask("Sửa tọa độ",[["lat","Vĩ độ",place.lat,"number",-90],["lng","Kinh độ",place.lng,"number",-180]],place.name);
      if(pos)await change(pos);
    }),button("Giá",async()=>{
      const v=await ask("Ước tính theo người",[["price","Giá (đ)",place.price?.expected,"number",1,true]],"Để trống nếu chưa rõ giá.");
      if(v)await change({price:v.price==null?null:{min:v.price,max:v.price,expected:v.price,source:"USER_ESTIMATE",checked_on:""}});
    }),button("Giờ mở",async()=>{
      const v=await ask("Thay các ca trong ngày",[["open","Mở",null,"time"],["close","Đóng",null,"time"]],state.draft.trip.date);
      if(v)await change({hours_source:"CURRENT",windows:[[minute(v.open),minute(v.close)||1440]]});
    }),button("Gỡ",async()=>{
      if(!await ask("Gỡ "+place.name+"?",[],"Mã này sẽ ngừng sử dụng. Các lịch chứa điểm này sẽ báo thiếu điểm."))return;
      render(await send("place.remove",{id:place.id,confirmed:true}));
      $("admin-id").value="";
      await managePage();
    }));
    list.append(row);
  }
  if(!id && page>1)list.append(button("Trang trước",()=>managePage(page-1)));
  if(!id && page*10<result.total)list.append(button("Trang sau",()=>managePage(page+1)));
}
bind("manage-catalog",async()=>{
  $("admin-filter").reset();
  await managePage();
  $("admin").showModal();
});
$("admin-filter").onsubmit=e=>{e.preventDefault();task(()=>managePage())};
$("admin-close").onclick=()=>$("admin").close();
async function shelf(){
  const {items}=await send("draft.list");
  const target=$("stored");target.replaceChildren();
  if(!items.length)target.append(node("p","Bạn chưa lưu lịch trình nào."));
  for(const x of items){
    const el=node("div",null,"item"),bar=node("div",null,"bar");
    el.append(node("strong",x.title),node("p",x.date+" · "+money(x.cost)+" · "+x.id),node("p",x.stops.join(" → ")));
    bar.append(button("Mở",async()=>{
      $("shelf").close();
      if(await discard())render(await send("draft.open",{draft_id:x.id,discard:true}));
    }));
    for(const [op,label] of [["rename","Đổi tên"],["copy","Nhân bản"],["remove","Xóa"]]){
      bar.append(button(label,async()=>{
        const v=await ask(label+" lịch?",op==="rename"?[["title","Tên mới",x.title,"text"]]:[],x.title);
        if(!v)return;
        if(state.draft_id===x.id&&op!=="copy"){
          if(!await discard())return;
          state=await send("draft.close",{discard:true});mode("home");
        }
        await send("draft."+op,{draft_id:x.id,revision:x.revision,confirmed:true,...v});
        await shelf();
      }));
    }
    el.append(bar);target.append(el);
  }
  if(!$("shelf").open)$("shelf").showModal();
}
function enterPlan(index=null,save=false){
  task(async()=>{
    const id=lastPlanId;
    if(!id)return;
    if(state.active && state.origin?.plan_id===id){
      render(state);
    }else{
      if(!await discard())return;
      render(await send("draft.import",{plan_id:id,session_id:SESSION_ID,discard:true}));
    }
    if(index!=null)await openSearch(index);
    else if(save)await saveTrip();
  });
}
function bind(id,fn){$(id).onclick=()=>task(fn)}
bind("manual-start",()=>setup(false));
bind("auto-start",()=>mode("auto"));
bind("resume",()=>render(state));
bind("auto-home",()=>mode("home"));
bind("back",async()=>{if(await canLeave())mode("home")});
bind("edit-trip",()=>setup(true));
bind("cancel-trip",()=>editingTrip?render(state):mode("home"));
bind("add",()=>openSearch(null));
bind("undo",async()=>render(await send("undo")));
bind("redo",async()=>render(await send("redo")));
bind("verify",async()=>render(await send("session.state")));
bind("save",saveTrip);
bind("close-trip",async()=>{
  if(!await discard())return;
  state=await send("draft.close",{discard:true});mode("home");
});
bind("stop-search",()=>$("catalog").hidden=true);
bind("new-place",()=>addPlace());
bind("pin-itinerary",()=>{
  if(!goongReady)throw Error("Bản đồ chưa sẵn sàng. Bạn có thể nhập tọa độ.");
  window.itineraryMapPick=true;toast("Bấm bản đồ để chọn điểm ghé.");
});
window.pickItineraryPoint=point=>{
  if(!window.itineraryMapPick || $("catalog").hidden)return;
  window.itineraryMapPick=false;
  task(()=>addPlace({...point,name:point.name||"Điểm ghim"},replacing));
};
bind("favorites",async()=>{
  const {items}=await api("manual-bookmarks",{});
  $("matches").replaceChildren(node("p","Đã đánh dấu · chọn điểm hoặc nhập thông tin"));
  for(const item of items){
    $("matches").append(button(item.name,async()=>{
      if(item.place_id.startsWith("P")){$("term").value=item.name;await search()}
      else await addPlace(item);
    }));
  }
});
async function lookupOnlinePlaces(){
  const text = $("term").value.trim();
  if(!text)throw Error("Nhập tên hoặc địa chỉ cần tra.");
  const index = replacing;
  const trip = state.draft.trip;
  const {items, provider} = await api("manual-lookup",{text,lat:trip.start_lat,lng:trip.start_lng,date:trip.date});
  if($("catalog").hidden || replacing !== index || $("term").value.trim() !== text)return;
  const list = $("matches");
  const source = provider === "tomtom" ? "TomTom" : "Goong";
  const summary = items.length ? "Kết quả từ " + source : "Chưa có kết quả phù hợp. Thử nhập tên đầy đủ hoặc thêm địa chỉ.";
  list.replaceChildren(node("p",summary));
  for(const point of items){
    const row = node("div",null,"item");
    row.append(node("strong",point.label));
    if(point.address && point.address !== point.label)row.append(node("p",point.address));
    row.append(button("Chọn địa điểm",()=>addPlace({...point,name:point.label || text},index)));
    list.append(row);
  }
}
bind("online",lookupOnlinePlaces);
$("find").onsubmit=e=>{e.preventDefault();task(search)};
for(const id of ["my","library","btn-history"])bind(id,shelf);
$("exit-shelf").onclick=()=>$("shelf").close();
window.addEventListener("beforeunload",e=>{if(state.dirty||pending){e.preventDefault();e.returnValue=""}});
window.addEventListener("resize",()=>{if(state.active&&document.body.dataset.mode==="manual"&&$("setup").hidden)drawManual()});
task(async()=>{
  const health=await api("health");
  if(!health.h2){$("auto-start").disabled=true;$("auto-label").textContent="Chưa bật gợi ý trong bản này"}
  state=await send("session.state");
  if(state.active)render(state);
});
