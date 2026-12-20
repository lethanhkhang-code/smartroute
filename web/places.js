let browseMode = "", browseVersion = 0, browseTimer, pins = [], infoVersion = 0;

// Dùng nhãn mà người dùng bấm, không lấy ID nội bộ của ô bản đồ làm place_id.
function mapFeature(event) {
  const features = goongMap.queryRenderedFeatures(event.point);
  for (const feature of features) {
    if (feature.layer.type !== "symbol") continue;
    const attrs = feature.properties || {};
    const name = attrs.name || attrs.name_vi || attrs.st_name || attrs.label || attrs.name_en;
    if (typeof name !== "string" || !name.trim()) continue;
    const [lng,lat] = feature.geometry.type === "Point"
      ? feature.geometry.coordinates : [event.lngLat.lng,event.lngLat.lat];
    return {name:name.trim(), lat, lng, place_id:attrs.place_id};
  }
  return null;
}

function startPlace(req) {
  return {name:req.start_label || "Điểm xuất phát", lat:req.start_lat, lng:req.start_lng,
    place_id:req.start_place_id, pin:/^Điểm đã chọn/.test(req.start_label),
    sample: Boolean(lastPayload?.places)};
}

function bindPlace(el, place) {
  el.tabIndex = 0;
  el.setAttribute("role","button");
  el.setAttribute("aria-label","Thông tin " + place.name);
  el.title = "Xem " + place.name;
  el.onclick = event => {
    event.stopPropagation();
    openPlace(place);
  };
  el.onkeydown = event => {
    if (event.key === "Enter" || event.key === " ") {
      event.preventDefault();
      el.click();
    }
  };
}

function clearPins() {
  pins.forEach(pin=>pin.remove());
  pins = [];
}

function pinPlace(place) {
  if (!goongReady || place.lat == null) return;
  const el = document.createElement("div");
  el.className = "place-pin";
  el.textContent = place.saved ? "★" : "●";
  bindPlace(el,place);
  pins.push(new goongjs.Marker(el).setLngLat([place.lng,place.lat]).addTo(goongMap));
}

function placeLink(parent, text, url) {
  if (!url || !/^https?:\/\//i.test(url)) return;
  const a = document.createElement("a");
  a.href = url;
  a.textContent = text + " ↗";
  a.target = "_blank";
  a.rel = "noopener noreferrer";
  parent.append(a);
}

async function fetchInfo(place, version, google) {
  const box = $(google ? "google-info" : "extra-info");
  box.textContent = "Đang lấy thông tin…";
  try {
    const info = await api("place-info", {
      source:google ? "google" : place.place_id && !place.place_id.startsWith("pin:") ? "goong" : "map",
      place_id:place.place_id, pin:place.pin,
      google_id:place.google_id, name:place.name, address:place.address, lat:place.lat, lng:place.lng
    });
    if (version !== infoVersion) return;
    box.replaceChildren();
    function line(value, tag="p") {
      if (!value) return;
      const el = document.createElement(tag);
      el.textContent = value;
      box.append(el);
    }
    const hours = info.currentOpeningHours || info.regularOpeningHours;
    if (google) {
      line("Google Maps","strong");
      line(info.displayName?.text);
      line(info.formattedAddress);
    } else {
      $("place-source").textContent = [info.category || "Địa điểm","Goong"].join(" · ");
      if (info.address) {
        place.address = info.address;
        $("place-address").textContent = info.address;
      }
      if (info.place_id && !place.place_id?.startsWith("pin:")) place.place_id = info.place_id;
      if (info.unmatched) {
        $("place-address").textContent = place.address || (info.nearby ? "Gần " + info.nearby : "Chưa có địa chỉ chi tiết.");
        if (!place.pin) line("Chưa xác nhận được thông tin chi tiết của địa điểm này.","small");
      }
      line(info.area);
      if (info.code) line("Mã vị trí " + info.code,"small");
    }
    if (info.rating != null) line("★ " + info.rating + "/5" +
      (info.userRatingCount != null ? " · " + info.userRatingCount + " đánh giá" : ""));
    if (typeof hours?.openNow === "boolean") line(hours.openNow ? "Đang mở cửa" : "Đang đóng cửa","strong");
    const days = hours?.weekdayDescriptions || info.hours;
    if (Array.isArray(days) && days.length) {
      const details = document.createElement("details");
      const summary = document.createElement("summary");
      summary.textContent = "Giờ mở cửa trong tuần";
      details.append(summary, document.createTextNode(days.join("\n")));
      box.append(details);
    }
    const phone = info.nationalPhoneNumber || info.phone;
    if (phone) {
      const call = document.createElement("a");
      call.textContent = "Gọi " + phone;
      call.href = "tel:" + String(phone).replace(/[^+0-9]/g,"");
      box.append(call);
    }
    placeLink(box,"Website",info.websiteUri || info.website);
    if (!google) placeLink(box,"Xem trên Goong",info.url);
    if (google && info.googleMapsUri?.startsWith("https://")) $("google-link").href = info.googleMapsUri;
    for (const credit of info.attributions || []) {
      if (credit.providerUri) placeLink(box,credit.provider,credit.providerUri);
      else line(credit.provider,"small");
    }
  } catch (err) {
    if (version === infoVersion) box.textContent = google ? err.message : "Chưa tải được thông tin bổ sung từ Goong.";
  }
}

async function openPlace(original) {
  const place = {...original};
  const version = ++infoVersion;
  const google = Boolean(place.google_url);
  const modal = $("place-info");
  const star = $("star-place");
  const message = $("place-message");
  message.textContent = "";
  $("place-name").textContent = place.name;
  $("place-source").textContent = google ? "LIÊN KẾT ĐÃ LƯU" : place.arrival_at ? "ĐIỂM DỪNG" : "ĐỊA ĐIỂM";
  $("place-address").textContent = place.address || (google ? "Xem thông tin mới nhất trên Google Maps." : "Chưa có địa chỉ chi tiết.");
  $("place-data").replaceChildren();
  function detail(label,value) {
    const dt = document.createElement("dt"), dd = document.createElement("dd");
    dt.textContent = label;
    dd.textContent = value;
    $("place-data").append(dt,dd);
  }
  if (place.arrival_at && !place.finish_at) {
    detail("Giờ đến dự kiến",place.arrival_at.slice(11,16));
    if(Number.isFinite(place.travel_minutes))detail("Chặng cuối",place.travel_minutes+" phút");
  } else if (place.arrival_at) {
    detail("Giờ ghé dự kiến", place.arrival_at.slice(11,16) + " – " + place.finish_at.slice(11,16));
    detail("Di chuyển",place.travel_minutes + " phút");
    detail("Thời gian ghé",place.visit_minutes + " phút");
    if (place.price) detail("Ước tính / người",fmtVnd(place.price.min) + " – " + fmtVnd(place.price.max));
  }
  if (!google) detail("Tọa độ",place.lat.toFixed(5) + ", " + place.lng.toFixed(5));
  $("google-link").href = place.google_url || "https://www.google.com/maps/search/?api=1&query=" +
    encodeURIComponent(place.address ? place.name + ", " + place.address : place.lat + "," + place.lng);
  $("from-place").hidden = google || Boolean(selectedStart &&
    selectedStart.lat === place.lat && selectedStart.lng === place.lng);
  $("from-place").disabled = busy;
  $("from-place").onclick = () => {
    modal.close();
    hidePlaces();
    chooseStart(place,place.name);
  };
  $("to-place").hidden=google||!Number.isFinite(place.lat)||!Number.isFinite(place.lng)|| (document.body.dataset.mode==="manual" && $("setup").hidden);
  $("to-place").onclick=()=>{modal.close();hidePlaces();window.chooseDestination?.(place,place.name);};
  star.disabled = true;
  star.textContent = "Đang kiểm tra…";
  $("extra-info").replaceChildren();
  $("google-info").replaceChildren();
  const more = $("more-google");
  more.hidden = true;
  more.disabled = false;
  modal.showModal();
  const goongPlace = !google && !place.sample && !/^SIM[0-9]+$/.test(place.place_id || "");
  if (goongPlace) await fetchInfo(place,version,false);
  if (version !== infoVersion) return;
  if (!place.place_id && !google) {
    place.place_id = "pin:" + place.lat.toFixed(6) + "," + place.lng.toFixed(6) + ":" + place.name;
  }
  let saved = Boolean(place.saved);
  function label() {
    star.textContent = saved ? "★ Bỏ lưu" : "☆ Lưu địa điểm";
    star.disabled = false;
  }
  try {
    const result = await api("places",{mode:"status",id:place.place_id || place.id});
    if (version !== infoVersion) return;
    saved = result.saved;
    if (result.google_enabled && (place.google_id || goongPlace)) {
      more.hidden = false;
      more.onclick = async () => {
        more.disabled = true;
        await fetchInfo(place,version,true);
        if (version === infoVersion) more.disabled = false;
      };
    }
  } catch (err) { if (version === infoVersion) message.textContent = err.message; }
  if (version !== infoVersion) return;
  label();
  star.onclick = async () => {
    star.disabled = true;
    try {
      const result = await api("bookmark",{item:place,save:!saved});
      saved = result.item.saved;
      place.saved = saved;
      if (browseMode === "saved" || browseMode === "region") loadPlaces(browseMode);
      if (version === infoVersion) message.textContent = saved ? "Đã lưu trên máy này." : "Đã bỏ khỏi danh sách lưu.";
    } catch (err) {
      if (version === infoVersion) message.textContent = err.message;
    } finally {
      if (version === infoVersion) label();
    }
  };
}

function hidePlaces() {
  clearTimeout(browseTimer);
  browseVersion++;
  browseMode = "";
  clearPins();
  $("found").classList.add("hidden");
  $("in-view").setAttribute("aria-pressed","false");
}

function refreshRegion() {
  if(document.body.dataset.mode==="manual")return refreshManualRegion();
  if (browseMode !== "region") return;
  clearTimeout(browseTimer);
  browseTimer = setTimeout(()=>loadPlaces("region"),200);
}

async function loadPlaces(mode) {
  if(document.body.dataset.mode!=="auto")return;
  clearTimeout(browseTimer);
  const token = ++browseVersion;
  browseMode = mode;
  clearPins();
  const list = $("found-items"), title = $("found-title");
  list.replaceChildren();
  title.textContent = "Đang tra cứu…";
  $("found").classList.remove("hidden");
  $("add-google").classList.toggle("hidden", mode !== "saved");
  $("in-view").setAttribute("aria-pressed",String(mode === "region"));
  const center = goongReady ? goongMap.getCenter() : {};
  const query = {mode,text:$("find-place").value,lat:center.lat,lng:center.lng};
  if (mode === "region") {
    if (!goongReady) {
      title.textContent = "Đang chờ bản đồ trực tuyến để lọc theo vùng.";
      return;
    }
    const b = goongMap.getBounds();
    query.bounds = [b.getSouth(),b.getWest(),b.getNorth(),b.getEast()];
  }
  try {
    const result = await api("places",query);
    if (token !== browseVersion) return;
    title.textContent = mode === "region" ? "Trong vùng · " + result.items.length + "/" + result.total +
      " điểm đã tra" : mode === "saved" ? "Đã lưu · " + result.items.length :
      result.source === "Trie" ? "Gợi ý trên máy" : "Kết quả tìm kiếm";
    if (!result.items.length) {
      list.textContent = mode === "saved" ? "Lưu quán từ kết quả tìm kiếm hoặc thêm liên kết bên dưới." :
        mode === "region" ? "Chưa có điểm đã tra trong vùng này." : "Chưa tìm thấy. Thử gõ thêm tên đường.";
    }
    for (const place of result.items) {
      const button = document.createElement("button");
      const name = document.createElement("strong"), address = document.createElement("small");
      name.textContent = (place.saved ? "★ " : "") + place.name;
      address.textContent = place.google_url ? "Google Maps" : place.address || "Xem chi tiết";
      button.append(name,address);
      button.onclick = () => {
        if (goongReady && place.lat != null) goongMap.flyTo({center:[place.lng,place.lat], zoom:16});
        openPlace(place);
      };
      list.append(button);
      pinPlace(place);
    }
  } catch (err) {
    if (token === browseVersion) title.textContent = err.message;
  }
}

document.addEventListener("DOMContentLoaded",()=>{
  $("hide-found").onclick = hidePlaces;
  $("saved-places").onclick = ()=>loadPlaces("saved");
  $("in-view").onclick = ()=>browseMode === "region" ? hidePlaces() : loadPlaces("region");
  $("find-place").oninput = event => {
    hidePlaces();
    if (event.target.value.trim()) browseTimer = setTimeout(()=>loadPlaces("search"),350);
  };
  $("find-place").onkeydown = event => {
    if (event.key === "Escape") hidePlaces();
    if (event.key === "Enter" && event.target.value.trim()) loadPlaces("search");
  };
  let googleId = "";
  $("google-search").onclick = async () => {
    const results = $("google-results");
    results.replaceChildren();
    $("google-search").disabled = true;
    $("link-message").textContent = "Đang tìm…";
    try {
      const {items} = await api("google-search",{text:$("google-query").value});
      $("link-message").textContent = items.length ? "" : "Chưa tìm thấy quán.";
      for (const item of items) {
        const button = document.createElement("button");
        button.type = "button";
        button.textContent = [item.displayName?.text,item.formattedAddress].filter(Boolean).join(" · ");
        button.onclick = () => {
          googleId = item.id;
          $("google-url").value = "https://www.google.com/maps/search/?api=1&query=place&query_place_id=" + encodeURIComponent(item.id);
          $("alias").focus();
          $("link-message").textContent = "Nhập tên tự đặt để lưu địa điểm này.";
        };
        results.append(button);
        for (const attr of item.attributions || []) {
          const credit = document.createElement("small");
          credit.textContent = attr.provider + " " + (attr.providerUri || "");
          results.append(credit);
        }
      }
      if (items.length) {
        const brand = document.createElement("div");
        brand.textContent = "Google Maps";
        results.append(brand);
      }
    } catch (err) { $("link-message").textContent = err.message; }
    finally { $("google-search").disabled = false; }
  };
  $("google-url").oninput = () => { googleId = ""; };
  $("add-google").onclick = () => {
    $("link-message").textContent = "";
    googleId = "";
    $("google-form").reset();
    $("google-results").replaceChildren();
    $("import-link").showModal();
  };
  $("google-form").onsubmit = async event => {
    event.preventDefault();
    try {
      await api("bookmark",{save:true,item:{google_id:googleId,google_url:$("google-url").value.trim(),name:$("alias").value.trim()}});
      $("import-link").close();
      $("google-form").reset();
      loadPlaces("saved");
    } catch (err) { $("link-message").textContent = err.message; }
  };
});
