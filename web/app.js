let SESSION_ID = "n1_" + Math.random().toString(36).slice(2, 10);
let lastPayload = null;
let lastPlanId = null;
let suggestedDep = null;

let goongMap = null;
let goongReady = false;
let mapMarkers = [];
let startMarker = null;
let selectedStart = null;
let selectedDestination;
function destinationMarkerElement(label) {
  const element=document.createElement("div");element.className="destination-pin";
  element.title="Điểm đến: "+(label||"");element.setAttribute("aria-label",element.title);
  const flag=document.createElement("span");flag.className="destination-flag";flag.textContent="⚑";
  const name=document.createElement("span");name.className="destination-pin-label";name.textContent="Điểm đến";
  element.append(flag,name);element.onclick=event=>event.stopPropagation();
  return element;
}
let suggestTimer, suggestionVersion = 0;
const suggestCache = new Map();
const originInput = document.getElementById("origin");
const suggestions = document.getElementById("suggestions");
function closeSuggestions() {
  clearTimeout(suggestTimer);
  suggestionVersion++;
  suggestions.classList.add("hidden");
}

function chooseStart(point, label) {
  if (document.body.dataset.mode === "manual") {
    window.chooseManualStart?.(point, label);
    return;
  }
  closeSuggestions();
  originInput.value = "";
  startMarker?.remove();
  selectedStart = {lat:point.lat, lng:point.lng, label, place_id:point.place_id};
  if (goongReady) {
    startMarker = new goongjs.Marker().setLngLat([point.lng, point.lat]).addTo(goongMap);
    const pin = startMarker.getElement();
    pin.classList.add("start-pin");
    bindPlace(pin,{...selectedStart,name:label || "Điểm đã chọn",pin:!label});
    if (label) goongMap.flyTo({center:[point.lng,point.lat],zoom:15});
  }
  showRoute(false);
  clearStart.textContent = "× Bỏ chọn · " + (label || "Ghim trên bản đồ");
  clearStart.classList.remove("hidden");
}

originInput.oninput = () => {
  closeSuggestions();
  const version = suggestionVersion;
  const text = originInput.value.trim();
  if (!text) return;
  suggestTimer = setTimeout(async () => {
    try {
      const center = goongReady ? goongMap.getCenter() : {};
      const cacheKey = JSON.stringify([text.toLowerCase(), center.lat, center.lng]);
      let result = suggestCache.get(cacheKey);
      if (!result) {
        result = await api("suggest", {text,lat:center.lat,lng:center.lng});
        if (result?.items?.length) {
          if (suggestCache.size > 50) suggestCache.clear();
          suggestCache.set(cacheKey, result);
        }
      }
      if (version !== suggestionVersion || busy) return;
      suggestions.replaceChildren();
      for (const place of result.items) {
        const button = document.createElement("button");
        button.textContent = place.name + (place.address ? "\n" + place.address : "");
        button.onclick = () => { chooseStart(place,place.name); openPlace(place); };
        suggestions.append(button);
      }
      if (!result.items.length) suggestions.innerHTML = "<p>Chưa có gợi ý. Thử nhập địa chỉ trong chat.</p>";
    } catch (error) {
      if (version !== suggestionVersion) return;
      suggestions.textContent = error.message;
    }
    suggestions.classList.remove("hidden");
  }, 500);
};
originInput.onkeydown = event => {
  if (event.key === "Escape") closeSuggestions();
  if (!suggestions.classList.contains("hidden") && event.key === "Enter") {
    event.preventDefault(); suggestions.querySelector("button")?.click();
  }
};
document.addEventListener("click",event=>{
  if (!event.target.closest(".origin")) closeSuggestions();
});
const clearStart = document.getElementById("clear-start");
clearStart.onclick = () => {
  startMarker?.remove();
  selectedStart = null;
  startMarker = null;
  clearStart.classList.add("hidden");
};

const $ = id => document.getElementById(id);
function showRoute(open) {
  $("chat-box").classList.toggle("hidden", open);
  $("result-panel").classList.toggle("hidden", !open);
  $("chat-tab").setAttribute("aria-pressed", !open);
  $("route-tab").setAttribute("aria-pressed", open);
}
$("chat-tab").onclick = () => showRoute(false);
const vehicle = $("vehicle");
const vehicleNames = {bike: "Xe máy", car: "Ô tô", walk: "Đi bộ"};

$("route-tab").onclick = () => {
  vehicle.value = currentRoute.request.vehicle;
  showRoute(true);
};
vehicle.onchange = () => {
  if (currentRoute && !$("result-panel").classList.contains("hidden")) plan("vehicle");
};
document.querySelectorAll(".idea").forEach(button => {
  button.onclick = () => {
    $("chat-input").value = button.dataset.text;
    $("chat-input").focus();
  };
});

function addMsg(role, text) {
  showRoute(false);
  const box = document.getElementById("chat-box");
  const div = document.createElement("div");
  div.className = `msg ${role}`;
  div.textContent = text;
  box.appendChild(div);
  box.scrollTop = box.scrollHeight;
  return div;
}

function fmtVnd(n) {
  return Number(n || 0).toLocaleString("vi-VN") + "đ";
}

async function loadMapLibrary() {
  const base = "https://cdn.jsdelivr.net/npm/@goongmaps/goong-js@1.0.9/dist/goong-js";
  const css = document.createElement("link");
  css.rel = "stylesheet";
  css.href = base + ".css";
  const script = document.createElement("script");
  script.src = base + ".js";
  await new Promise((resolve, reject) => {
    const timer = setTimeout(reject, 6000);
    script.onload = () => { clearTimeout(timer); resolve(); };
    script.onerror = () => { clearTimeout(timer); reject(); };
    document.head.append(css, script);
  });
}

async function initSystem() {
  // 1. Kiểm tra health
  try {
    const res = await fetch("/api/v1/health");
    const d = await res.json();
    document.getElementById("status-bar").textContent =
      !d.core_found ? "Chưa tìm thấy bộ lập tuyến" :
      !d.gemini_configured ? "Chế độ mẫu · Thiếu khóa Gemini" :
      d.goong_configured ? "Chat · " + d.model : "Chế độ mẫu · Thiếu khóa Goong";
  } catch {
    document.getElementById("status-bar").textContent = "Chưa kết nối được Gateway (port 8000)";
  }

  // 2. Khởi tạo bản đồ Goong Maps thật từ GOONG_API_MAPTILES trong .env
  try {
    const cfgRes = await fetch("/api/v1/config");
    const cfg = await cfgRes.json();
    if (cfg.goong_maptiles_key && !window.goongjs) await loadMapLibrary();
    if (window.goongjs && cfg.goong_maptiles_key) {
      goongjs.accessToken = cfg.goong_maptiles_key;
      goongMap = new goongjs.Map({
        container: "map",
        style: "https://tiles.goong.io/assets/goong_map_web.json",
        center: [106.6955, 10.7769], // Dinh Độc Lập, TP.HCM
        zoom: 14,
      });
      const map = goongMap;
      setTimeout(() => {
        if (!goongReady && goongMap === map) {
          map.remove();
          useCanvas();

        }
      }, 9000);
      if (document.body.dataset.mode==="manual" && window.manualRoute) drawManual();
      else if (currentRoute) drawOnGoongMap(currentRoute.request, currentRoute);
      goongMap.addControl(new goongjs.NavigationControl(), "top-right");
      goongMap.on("load", () => {
        goongReady = true;
        setupTraffic(map, cfg.traffic_configured);
        goongMap.on("moveend", refreshRegion);
        if (browseMode) loadPlaces(browseMode);
        $("route-canvas").classList.add("hidden");
        document.getElementById("map-caption").textContent = "Bấm tên địa điểm để xem thông tin · Bấm vùng trống để ghim điểm đi.";
        goongMap.on("click", event => {
          if (event.originalEvent?.target?.closest(".marker-badge,.place-pin,.start-pin,.destination-pin")) return;
          if (document.body.dataset.mode === "manual") {
            if (!$("setup").hidden && !pending) {
              const point = mapFeature(event) || event.lngLat;
              if (window.pickSetupPoint) window.pickSetupPoint(point);
              else window.chooseManualStart?.(point, point.name);
            } else if (!pending) {
              window.pickItineraryPoint?.(mapFeature(event) || event.lngLat);
            }
            return;
          }
          if(document.body.dataset.mode!=="auto")return;
          if (event.originalEvent?.target?.closest(".marker-badge,.place-pin,.start-pin,.destination-pin")) return;
          if(window.destinationMapPick && !busy){window.chooseDestination?.(mapFeature(event)||event.lngLat);return;}
          const place = mapFeature(event);
          if (place) {
            openPlace(place);
          } else if (!busy) {
            chooseStart(event.lngLat);
            openPlace({...selectedStart,name:"Điểm đã chọn",pin:true});
          }
        });
      });
      return;
    }
  } catch (e) {
    console.warn("Không tải được Goong Maps JS, chuyển sang Canvas ngoại tuyến:", e);
  }

  useCanvas();
}

function useCanvas() {
  destroyTraffic();
  goongMap = null;
  goongReady = false;
  $("empty-map").classList.remove("hidden");
  // Dự phòng Canvas chỉ khi không có mạng hoặc thiếu GOONG_API_MAPTILES
  document.getElementById("map").classList.add("hidden");
  document.getElementById("route-canvas").classList.remove("hidden");
  document.getElementById("map-caption").textContent = "Sơ đồ minh họa · Nhập điểm xuất phát trong chat";
  drawRouteCanvas(currentRoute?.request, currentRoute);
}

function clearGoongOverlays(keepTraffic=false) {
  if(!keepTraffic)updateTrafficRoute([]);
  mapMarkers.forEach((m) => m.remove());
  mapMarkers = [];
  if (goongMap && goongReady) {
    if (goongMap.getLayer("missing-line")) goongMap.removeLayer("missing-line");
    if (goongMap.getSource("missing-source")) goongMap.removeSource("missing-source");
    if (goongMap.getLayer("smartroute-line")) goongMap.removeLayer("smartroute-line");
    if (goongMap.getSource("smartroute-source")) goongMap.removeSource("smartroute-source");
  }
}

function drawOnGoongMap(req, route) {
  if (!goongMap) {
    $("route-canvas").classList.remove("hidden");
    $("map-caption").textContent = "Sơ đồ minh họa · Nhập điểm xuất phát trong chat";
    drawRouteCanvas(req, route);
    return;
  }

  // Chi lay duong di bo cho phuong an H2 dang xem.
  if(route !== window.manualRoute && req.vehicle === "walk" && !route.demo &&
     route.status === "OK" && route.stops.length && !route.loadingPath && !route.route_geometry){
    route.loadingPath = true;
    const points = [{lat:req.start_lat,lng:req.start_lng}];
    for(const stop of route.stops)points.push({lat:stop.lat,lng:stop.lng});
    api("manual-directions",{transport:"WALK",points})
      .then(result => {route.route_geometry = result.route_geometry || []; route.route_segments = result.route_segments;})
      .catch(() => {route.route_geometry = [];})
      .finally(() => {
        route.loadingPath = false;
        if(currentRoute === route && document.body.dataset.mode === "auto"){
          drawOnGoongMap(req,route);
        }
      });
  }

  const renderNow = () => {
    const active=document.body.dataset.mode==="manual" ? window.manualRoute : currentRoute;
    if(route!==active)return;
    clearGoongOverlays(true);
    const trafficRoads=[];
    $("map-caption").textContent = "Bấm tên địa điểm để xem thông tin · Bấm vùng trống để ghim điểm đi.";
    const bounds = new goongjs.LngLatBounds();
    const fallbackCoords = [];

    // Marker điểm xuất phát S
    if (req && typeof req.start_lat === "number" && typeof req.start_lng === "number") {
      const el = document.createElement("div");
      el.className = "marker-badge marker-start";
      el.textContent = "S";
      if(route!==window.manualRoute)bindPlace(el, startPlace(req));
      const m = new goongjs.Marker(el).setLngLat([req.start_lng, req.start_lat]).addTo(goongMap);
      mapMarkers.push(m);
      bounds.extend([req.start_lng, req.start_lat]);
      fallbackCoords.push([req.start_lng, req.start_lat]);
    }

    // Marker từng điểm dừng 1, 2, 3...
    if (route && route.status === "OK" && Array.isArray(route.stops)) {
      const visualStops=route.destination?[...route.stops,{...route.destination,isDestination:true}]:route.stops;
      visualStops.forEach((s, idx) => {
        const el = s.isDestination?destinationMarkerElement(s.name):document.createElement("div");
        if(!s.isDestination){el.className="marker-badge marker-stop";el.textContent=String(idx+1);}
        if(s.isDestination)window.clearTemporaryDestinationPin?.(s);
        if(route===window.manualRoute && !route.preview && !s.isDestination){
          el.onclick=()=>task(()=>showPoint(s.id));
        }else bindPlace(el, s);
        const m = new goongjs.Marker({element:el,anchor:s.isDestination?"bottom":"center"}).setLngLat([s.lng, s.lat]).addTo(goongMap);
        mapMarkers.push(m);
        bounds.extend([s.lng, s.lat]);
        fallbackCoords.push([s.lng, s.lat]);
      });

      const roads = [];
      const gaps = [];
      const missing = [];
      if (route.loadingPath) {
        $("map-caption").textContent = "Đang tải đường đi…";
      } else if (fallbackCoords.length >= 2) {
        if (route.route_segments?.length === fallbackCoords.length - 1) {
          route.route_segments.forEach((line, i) => {
            if (line.length >= 2) {
              roads.push(line);
            } else {
              gaps.push([fallbackCoords[i], fallbackCoords[i+1]]);
              missing.push((i === 0 ? "S" : i) + " → " + (i+1));
            }
          });
        } else if (route.route_geometry?.length >= 2) {
          roads.push(route.route_geometry);
        } else {
          gaps.push(fallbackCoords);
        }
        if (missing.length) {
          $("map-caption").textContent = "Chưa có đường đi cho chặng " + missing.join(", ") + ". Nét đứt chỉ minh họa.";
        } else if (gaps.length) {
          $("map-caption").textContent = "Nét đứt chỉ minh họa thứ tự ghé. Chưa có tuyến đường phố.";
        } else if (req.transport === "WALK" || req.vehicle === "walk") {
          $("map-caption").textContent = "Tuyến đi bộ từ TomTom · Thời gian trong lịch là ước tính.";
        }
        function drawLines(id, lines, paint) {
          if (!lines.length) return;
          for (const line of lines) {
            for (const point of line) bounds.extend(point);
          }
          goongMap.addSource(id+"-source", {
            type:"geojson",
            data:{type:"Feature",properties:{},geometry:{type:"MultiLineString",coordinates:lines}}
          });
          goongMap.addLayer({
            id:id+"-line", type:"line", source:id+"-source",
            layout:{"line-join":"round","line-cap":"round"}, paint
          });
        }
        drawLines("missing",gaps,{"line-color":"#64748b","line-width":3,"line-dasharray":[2,3]});
        drawLines("smartroute",roads,{"line-color":"#087964","line-width":5,"line-opacity":0.9});
        trafficRoads.push(...roads);
      }
    }

    updateTrafficRoute(trafficRoads);
    if (!bounds.isEmpty()) {
      goongMap.fitBounds(bounds, { padding: Math.min(65, $("map").clientHeight / 4), maxZoom: 16 });
    }
  };

  if (goongReady) {
    renderNow();
  } else {
    goongMap.once("load", () => {
      goongReady = true;
      renderNow();
    });
  }
}

function drawRouteCanvas(req, route) {
  const canvas = document.getElementById("route-canvas");
  if (canvas.classList.contains("hidden")) return;
  const rect = canvas.getBoundingClientRect();
  canvas.width = Math.max(400, rect.width);
  canvas.height = Math.max(300, rect.height);
  const ctx = canvas.getContext("2d");
  ctx.clearRect(0, 0, canvas.width, canvas.height);

  const pts = [];
  if (req && typeof req.start_lat === "number" && typeof req.start_lng === "number") {
    pts.push({ label: "S", name: req.start_label || "Xuất phát", lat: req.start_lat, lng: req.start_lng, isStart: true });
  }
  if (route && route.status === "OK" && Array.isArray(route.stops)) {
    route.stops.forEach((s, i) => pts.push({ label:s.isDestination?"Đ":String(i + 1),name:s.name,lat:s.lat,lng:s.lng,isStart:false,place:s}));
    if(route.destination)pts.push({label:"Đ",name:route.destination.name,lat:route.destination.lat,lng:route.destination.lng,place:route.destination});
  }
  canvas.onclick = null;
  if (!pts.length) return;

  const minLat = Math.min(...pts.map((p) => p.lat)), maxLat = Math.max(...pts.map((p) => p.lat));
  const minLng = Math.min(...pts.map((p) => p.lng)), maxLng = Math.max(...pts.map((p) => p.lng));
  $("empty-map").classList.add("hidden");
  const pad = 66;
  const spanLat = Math.max(0.002, maxLat - minLat);
  const spanLng = Math.max(0.002, maxLng - minLng);
  const coords = pts.map((p) => ({
    x: pad + ((p.lng - minLng) / spanLng) * (canvas.width - pad * 2),
    y: canvas.height - pad - ((p.lat - minLat) / spanLat) * (canvas.height - pad * 2),
  }));

  canvas.onclick = event => {
    const x = event.offsetX * canvas.width / canvas.clientWidth;
    const y = event.offsetY * canvas.height / canvas.clientHeight;
    const i = coords.findIndex((p,i) => Math.hypot(x-p.x,y-p.y) < 20);
    if(i<0)return;
    if(route===window.manualRoute && !route.preview && !pts[i].place?.isDestination){
      if(pts[i].isStart)return toast(req.start_label);
      const place=route.stops[Number(pts[i].label)-1];
      return task(()=>showPoint(place.id));
    }
    openPlace(pts[i].isStart ? startPlace(req) : pts[i].place);
  };

  if (coords.length >= 2) {
    ctx.strokeStyle = "#087964";
    ctx.lineWidth = 3;
    ctx.beginPath();
    ctx.moveTo(coords[0].x, coords[0].y);
    for (let i = 1; i < coords.length; i++) ctx.lineTo(coords[i].x, coords[i].y);
    ctx.stroke();
  }
  pts.forEach((p, idx) => {
    const { x, y } = coords[idx];
    ctx.beginPath();
    ctx.arc(x, y, p.isStart ? 15 : 13, 0, Math.PI * 2);
    ctx.fillStyle = p.isStart ? "#0f172a" : p.label==="Đ" ? "#b6362c" : "#087964";
    ctx.fill();
    ctx.fillStyle = "#ffffff";
    ctx.font = "bold 12px Segoe UI";
    ctx.textAlign = "center";
    ctx.textBaseline = "middle";
    ctx.fillText(p.label, x, y);
    ctx.fillStyle = "#0f172a";
    ctx.textAlign = "left";
    
  });
}

function renderPlanResult(req, route) {
  const panel = document.getElementById("result-panel");
  const warnBox = document.getElementById("warnings-box");
  const stopsBox = document.getElementById("stops-box");
  const btnSave = document.getElementById("btn-save");
  const btnTime = document.getElementById("btn-confirm-time");

  hidePlaces();
  currentRoute = route;
  $("edit-copy").classList.toggle("hidden", !route.plan_id);
  $("choices").classList.toggle("hidden", routes.length < 2);
  $("position").textContent = "Phương án " + (routeIndex + 1) + "/" + routes.length;
  $("previous").disabled = routeIndex === 0;
  $("next").disabled = routeIndex === routes.length - 1;
  $("estimate").classList.toggle("hidden", route.status !== "OK" || !!lastPayload.places);
  $("different").classList.toggle("hidden", !req.dish && !req.venue);
  $("different").textContent = req.dish ? "Tìm quán khác" : "Đổi quán";
  $("route-tab").disabled = false;
  $("offline-form").classList.add("hidden");
  showRoute(true);
  panel.scrollTop = 0;
  $("route-title").textContent = route.status === "OK" ? "Lộ trình · " + route.stops.length + " điểm" : "Cần điều chỉnh";
  document.querySelector(".metrics").classList.toggle("hidden", route.status !== "OK");
  stopsBox.innerHTML = "";
  warnBox.classList.add("hidden");
  btnSave.classList.add("hidden");
  btnTime.classList.add("hidden");
  lastPlanId = null;
  suggestedDep = null;

  if (req) {
    document.getElementById("f-time").value = req.time_minutes ?? 120;
    document.getElementById("f-budget").value = req.budget ?? 250000;
    document.getElementById("f-stops").value = req.max_stops ?? 4;
    document.getElementById("f-dep").value = req.departure_at?.slice(0,16) ?? "";
  }
  if (!route) return;

  const notes = [];
  if (route.optimization_objective === "DISTANCE" && route.status === "OK") {
    const km=(route.total_distance_meters/1000).toFixed(2);
    const basis=route.distance_basis === "ROAD" ? "km đường bộ" : "km ước tính theo tọa độ";
    notes.push((routeIndex===0 ? "Tuyến ngắn nhất trong tập ứng viên phù hợp" : "Phương án thay thế ưu tiên quãng đường") + ` · ${km} ${basis}.`);
  }
  if (Array.isArray(route.warnings) && route.warnings.length) notes.push("Cảnh báo: " + route.warnings.join("; "));
  if (Array.isArray(route.filtered) && route.filtered.length) {
    notes.push("Đã lọc bỏ: " + route.filtered.map((f) => `${f.id} (${f.reason})`).join(", "));
  }
  if (notes.length) {
    warnBox.textContent = notes.join(" | ");
    warnBox.classList.remove("hidden");
  }

  if (route.status === "OK") {
    document.getElementById("m-cost").textContent = fmtVnd(route.total_cost);
    document.getElementById("m-range").textContent = `${fmtVnd(route.min_cost)} – ${fmtVnd(route.max_cost)}`;
    document.getElementById("m-time").textContent = `${route.total_min} phút`;

    function stop(index, name, details, price) {
      const card = document.createElement("div");
      card.className = "stop-card";
      card.dataset.index = index;
      for (const line of [name, details, price]) {
        if (!line) continue;
        const row = document.createElement("div");
        row.className = card.childElementCount ? "stop-meta" : "stop-title";
        row.textContent = line;
        card.appendChild(row);
      }
      bindPlace(card, index === "S" ? startPlace(req) : index === "Đ" ? route.destination : route.stops[index - 1]);
      if(index!=="S" && index!=="Đ" && route.plan_id){
        const replace=document.createElement("button");
        replace.textContent="Thay thế";
        replace.onclick=event=>{event.stopPropagation(); enterPlan(index-1);};
        card.append(replace);
      }
      stopsBox.appendChild(card);
    }
    stop("S", req.start_label, vehicleNames[req.vehicle] + " · Xuất phát lúc " + req.departure_at.slice(11,16));
    route.stops.forEach((s, i) => {
      const intent=s.intent ? [s.intent.dish,s.intent.venue,s.intent.area].filter(Boolean).join(" · ") || s.intent.tag : "";
      const distance=Number.isFinite(s.travel_distance_meters) ? " · "+(s.travel_distance_meters/1000).toFixed(2)+" km" : "";
      const hours = s.arrival_at.slice(11,16) + " – " + s.finish_at.slice(11,16);
      const wait = s.wait_minutes ? " · Chờ " + s.wait_minutes + " phút" : "";
      const address = s.address?.startsWith(s.name + ", ") ? s.address.slice(s.name.length + 2) : s.address;
      stop(i + 1, s.name, (intent ? "Nhu cầu: "+intent+"\n" : "") + (address ? address + "\n" : "") + hours + " · Đi " + s.travel_minutes + " phút" + distance + wait,
        "Ghé " + s.visit_minutes + " phút · " + (s.price ? fmtVnd(s.price.expected) + "/người" : "Chưa rõ giá"));
    });

    if(route.destination)stop("Đ",route.destination.name,"Điểm đến cuối chuyến · Đi "+route.destination.travel_minutes+" phút · Đến lúc "+route.destination.arrival_at.slice(11,16));

    if (route.plan_id) {
      lastPlanId = route.plan_id;
      btnSave.textContent = route.saved ? "Đã lưu ✓" : "Lưu lộ trình";
      btnSave.disabled = !!route.saved;
      btnSave.classList.remove("hidden");
    }
  } else if (route.status === "FALLBACK") {
    document.getElementById("m-cost").textContent = "-";
    document.getElementById("m-range").textContent = "-";
    document.getElementById("m-time").textContent = route.reason || "FALLBACK";
    warnBox.textContent = [route.message || route.reason, route.suggestion].filter(Boolean).join(" ");
    warnBox.classList.remove("hidden");
    if (route.suggested_departure_at) {
      suggestedDep = route.suggested_departure_at;
      btnTime.textContent = `Xác nhận đổi giờ sang ${suggestedDep.slice(11, 16)}`;
      btnTime.classList.remove("hidden");
    }
  }

  drawOnGoongMap(req, route);
}


let currentRoute = null;
let routes = [];
const skipped = new Set();
let routeIndex = 0;

function selectRoute(index) {
  routeIndex = index;
  const route = routes[index];
  lastPayload.request = route.request;
  renderPlanResult(route.request, route);
}
$("previous").onclick = () => selectRoute(routeIndex - 1);
$("next").onclick = () => selectRoute(routeIndex + 1);
$("remove-route").onclick = () => {
  currentRoute.stops?.forEach(stop => skipped.add(stop.id));
  routes.splice(routeIndex, 1);
  if (routes.length) {
    selectRoute(Math.min(routeIndex, routes.length - 1));
    return;
  }
  currentRoute = lastPayload = lastPlanId = null;
  skipped.clear();
  SESSION_ID = crypto.randomUUID();
  $("route-tab").disabled = true;
  clearGoongOverlays();
  $("map-caption").textContent = "Bấm tên địa điểm để xem thông tin · Bấm vùng trống để ghim điểm đi.";
  if (!goongMap) useCanvas();
  addMsg("bot", "Đã xóa lộ trình đang xem. Lịch sử đã lưu được giữ nguyên.");
};
$("different").onclick = () => {
  const dish = currentRoute.request.dish || "ăn";
  currentRoute.stops?.forEach(stop => skipped.add(stop.id));
  plan("chat", "Tìm quán " + dish + " khác gần điểm xuất phát", [...skipped]);

};
let busy = false;
window.addEventListener("resize", () => {
  if (!goongMap && currentRoute && document.body.dataset.mode==="auto") drawRouteCanvas(currentRoute.request, currentRoute);
});

async function api(path, data) {
  const controller = new AbortController();
  const timer = setTimeout(()=>controller.abort(), path==="manual" ? 30000 : 90000);
  let response, result;
  try {
    const options = {signal:controller.signal};
    if(data) Object.assign(options,{method:"POST",headers:{"Content-Type":"application/json"},body:JSON.stringify(data)});
    response = await fetch("/api/v1/"+path, options);
    result = await response.json();
  } catch(error) {
    if(controller.signal.aborted)throw Error("Quá thời gian chờ. Tải lại để kiểm tra phiên trước khi thử lại.");
    throw error;
  } finally {
    clearTimeout(timer);
  }
  if (result.status === "ERROR" || (!response.ok && !result.route && result.status !== "FALLBACK")) {
    throw new Error(result.message || "Không thể xử lý yêu cầu.");
  }
  return result;
}

async function plan(mode, message, excludeIds) {
  if (busy) return;
  busy = true;
  closeSuggestions();
  const controls = document.querySelectorAll("#origin, #destination-input, #pick-destination, #clear-destination, #vehicle, #route-tab, #btn-save, .sidebar form button, .sidebar form input, #btn-sample, #btn-confirm-time, #clear-start, .idea, .manage button, #choices button");
  controls.forEach(el => el.disabled = true);
  if (message) addMsg("user", message);
  const loading = addMsg("bot", "Đang tìm lộ trình…");
  try {
    let payload, route, answer;
    if (mode === "chat") {
      const idea = [...document.querySelectorAll(".idea")].find(btn => btn.dataset.text === message);
      if(!$("destination-input").checkValidity())throw Error("Chọn một điểm đến hợp lệ trước khi gửi yêu cầu.");
      const data = await api("chat", {
        session_id: SESSION_ID, vehicle: vehicle.value, message, exclude_ids: excludeIds, start: selectedStart,
        ...(selectedDestination!==undefined?{destination:selectedDestination}:{}),
        required_interests: idea?.dataset.tags.split(",")
      });
      route = data.route;
      answer = data.answer;
      payload = {request: data.request};
    } else {
      if (mode === "sample") {
        payload = await api("sample");
      } else if (mode === "vehicle") {
        payload = {...lastPayload};
      } else {
        const request = {...lastPayload.request,
          time_minutes: Number($("f-time").value), budget: Number($("f-budget").value),
          budget_scope: "WHOLE_GROUP", max_stops: Number($("f-stops").value),
          departure_at: $("f-dep").value + ":00+07:00"};
        payload = {...lastPayload, request};
      }
      payload.session_id = SESSION_ID;
      payload.vehicle = vehicle.value;
      payload.exclude_ids = mode === "sample" ? [] : [...skipped];
      if(selectedDestination!==undefined)payload.request={...payload.request,destination:selectedDestination};
      route = await api("plan", payload);
    }
    if (!route || route.status === "ERROR") throw new Error(route?.message || "Không tạo được lộ trình.");
    route.request ??= payload.request;
    lastPayload = {...payload, request: route.request};
    window.syncDestinationPicker?.(route.request.destination);
    loading.textContent = answer || (route.status === "OK"
      ? "Đã lập lộ trình " + route.total_min + " phút · " + fmtVnd(route.total_cost)
      : route.message || "Cần điều chỉnh yêu cầu.");
    if (selectedStart && mode === "chat") clearStart.onclick();
    if (!excludeIds && (mode === "chat" || mode === "sample")) skipped.clear();
    routes = [route, ...(route.alternatives || [])];
    selectRoute(0);
  } catch (error) {
    if (mode === "vehicle") vehicle.value = currentRoute.request.vehicle;
    loading.textContent = "Chưa hoàn tất. " + error.message;
    if (message) $("chat-input").value = message;
    showRoute(false);
  } finally {
    busy = false;
    controls.forEach(el => el.disabled = false);
    $("route-tab").disabled = !currentRoute;
    $("btn-save").disabled = !lastPlanId || !!currentRoute?.saved;
    $("previous").disabled = routeIndex === 0;
    $("next").disabled = routeIndex >= routes.length - 1;
  }
}

$("btn-sample").onclick = () => plan("sample");
$("btn-toggle-form").onclick = () => $("offline-form").classList.toggle("hidden");
$("offline-form").onsubmit = event => {
  event.preventDefault();
  plan("edit");
};
$("btn-confirm-time").onclick = () => {
  $("f-dep").value = suggestedDep.slice(0,16);
  plan("edit");
};
$("chat-form").onsubmit = event => {
  event.preventDefault();
  const message = $("chat-input").value.trim();
  if (!message || busy) return;
  $("chat-input").value = "";
  plan("chat", message);
};
$("btn-save").onclick = () => enterPlan(null,true);
$("edit-copy").onclick = () => enterPlan();
initSystem();
