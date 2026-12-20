// Chi cap nhat bieu mau; Core nhan thay doi khi nguoi dung bam Tao/Cap nhat.
(() => {
  const input = field.start_label, results = $("manual-suggestions");
  const help = $("manual-origin-help");
  let timer, version = 0, marker = null;
  function close() {
    clearTimeout(timer);
    version++;
    results.hidden = true;
  }
  window.closeManualSuggestions = close;
  window.resetManualOrigin = () => {
    close();
    input.setCustomValidity("");
    marker?.remove(); marker = null;
    help.textContent = "Nhập tên để tìm hoặc bấm bản đồ để chọn điểm xuất phát. Có thể nhập tọa độ khi ngoại tuyến.";
  };
  window.chooseManualStart = (point, label) => {
    if ($("setup").hidden || document.body.dataset.mode !== "manual") return;
    const lat = Number(point.lat), lng = Number(point.lng);
    if (!Number.isFinite(lat) || !Number.isFinite(lng) || Math.abs(lat) > 90 || Math.abs(lng) > 180) return;
    close();
    input.setCustomValidity("");
    input.value = label || point.name || `Điểm đã chọn (${lat.toFixed(5)}, ${lng.toFixed(5)})`;
    field.start_lat.value = lat;
    field.start_lng.value = lng;
    help.textContent = `Đã chọn: ${input.value}. Tọa độ đã được cập nhật.`;
    marker?.remove();
    if (goongReady) {
      marker = new goongjs.Marker().setLngLat([lng, lat]).addTo(goongMap);
      marker.getElement().classList.add("start-pin");
      goongMap.flyTo({center:[lng, lat], zoom:15});
    }
    window.previewSetupRoute?.();
  };
  input.addEventListener("input", () => {
    close();
    const text = input.value.trim(), token = version;
    input.setCustomValidity("Chọn một gợi ý hoặc cập nhật tọa độ để xác nhận điểm xuất phát mới.");
    help.textContent = "Tên mới chưa cập nhật tọa độ. Hãy chọn gợi ý, bấm bản đồ hoặc nhập lại tọa độ.";
    if (!text) return;
    timer = setTimeout(async () => {
      try {
        const center = goongReady ? goongMap.getCenter() : {lat:Number(field.start_lat.value), lng:Number(field.start_lng.value)};
        const result = await api("suggest", {text, lat:center.lat, lng:center.lng});
        if (token !== version || $("setup").hidden || document.body.dataset.mode !== "manual") return;
        results.replaceChildren();
        for (const place of result.items) {
          const button = document.createElement("button");
          button.type = "button";
          button.textContent = place.name + (place.address ? " · " + place.address : "");
          button.onclick = () => window.chooseManualStart(place, place.name);
          results.append(button);
        }
        if (!result.items.length) results.textContent = "Chưa tìm thấy. Thử tên đầy đủ, chọn bản đồ hoặc nhập tọa độ.";
        results.hidden = false;
      } catch (error) {
        if (token !== version) return;
        results.textContent = error.message;
        results.hidden = false;
      }
    }, 400);
  });
  for (const coordinate of [field.start_lat, field.start_lng]) {
    coordinate.addEventListener("input", () => {
      input.setCustomValidity("");
      close(); marker?.remove(); marker = null;
      help.textContent = "Đang dùng tọa độ bạn nhập. Kiểm tra tên và tọa độ trước khi tạo lịch.";
    });
  }
  input.addEventListener("keydown", event => {
    if (event.key === "Escape") close();
    if (event.key === "ArrowDown" && !results.hidden) {
      event.preventDefault(); results.querySelector("button")?.focus();
    }
    if (event.key === "Enter" && !results.hidden) {
      event.preventDefault(); results.querySelector("button")?.click();
    }
  });
  document.addEventListener("click", event => {
    if (event.target !== input && !results.contains(event.target)) close();
  });
})();
