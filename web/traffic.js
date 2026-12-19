// Chỉ tải các ô TomTom trong vùng đang xem khi người dùng bật lớp giao thông.
function setupTraffic(map, configured) {
  const id = "tomtom-flow";
  const button = $("traffic");
  const status = $("traffic-status");
  $("traffic-panel").classList.remove("hidden");

  function disable(message = "") {
    if (map.getLayer(id)) map.removeLayer(id);
    if (map.getSource(id)) map.removeSource(id);
    button.setAttribute("aria-pressed", "false");
    $("traffic-legend").classList.add("hidden");
    status.textContent = message;
  }

  button.onclick = () => {
    if (map.getSource(id)) return disable();
    if (!configured) return disable("Thiếu TOMTOM_API_KEY trong .env. Lưu khóa và khởi động lại máy chủ.");

    button.setAttribute("aria-pressed", "true");
    status.textContent = "Đang tải giao thông…";
    map.addSource(id, {
      type: "raster", tileSize: 512, maxzoom: 22,
      tiles: [location.origin + "/api/v1/traffic/{z}/{x}/{y}.png"]
    });
    // Để tên đường, ghim và lộ trình ở phía trên lớp giao thông.
    const before = map.getStyle().layers.find(l => l.type === "symbol" || l.id === "smartroute-line");
    map.addLayer({id, type: "raster", source: id, paint: {"raster-opacity": 0.84}}, before?.id);
  };

  map.on("sourcedata", event => {
    if (event.sourceId !== id || !event.tile || !event.isSourceLoaded || !map.getLayer(id)) return;
    status.textContent = "";
    $("traffic-legend").classList.remove("hidden");
  });
  map.on("error", event => {
    if (!map.getSource(id)) return;
    if (event.sourceId !== id && !event.error?.message?.includes("/api/v1/traffic/")) return;
    const code = event.error?.status;
    disable(code === 403 ? "Kiểm tra khóa và quyền TomTom Traffic API." :
      code === 429 ? "TomTom đang giới hạn lượt tra cứu." : "Chưa tải được giao thông. Hãy thử lại sau.");
  });
}
