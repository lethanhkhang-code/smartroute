"""[N1] gateway/app.py
May chu HTTP tich hop (dung thu vien chuan Python http.server - chay ngay khong can cai them goi ngoai):
- Phuc vu giao dien tinh web/ (index.html, style.css, app.js) tai http://127.0.0.1:8000
- Mo cac API:
    GET  /api/v1/health
    GET  /api/v1/config
    GET  /api/v1/sample
    POST /api/v1/parse
    POST /api/v1/plan
    POST /api/v1/chat
    POST /api/v1/save   (bat buoc confirmed=true & plan_id hop le)
    GET  /api/v1/history
"""

from __future__ import annotations

import json
import math
import mimetypes
import os
import sys
import uuid

from concurrent.futures import ThreadPoolExecutor
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from typing import Any
from urllib.parse import urlparse

# Cho phep chay truc tiep: python gateway/app.py hoac python -m gateway.app
if __package__ in (None, ""):
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from gateway.core import build_save_payload, find_core_exe, run_plan, run_save
from gateway.llm import LlmClient
from gateway import manual, traffic
from gateway.intent_routes import required_groups, distance_edges, assign_intents
from gateway.maps import SPEED, MapsClient, MapRateLimit, search_words
from gateway.places import PlaceBrowser, google_search, goong_info, google_info, resolve_map_point
from gateway.schema import ROOT_N1, load_env, normalize_request, select_candidates

WEB_DIR = ROOT_N1 / "web"
FIXTURE_DIR = ROOT_N1 / "core" / "data" / "fixtures"
HISTORY_FILE = ROOT_N1 / "core" / "data" / "history.jsonl"

HTTP_CODE = {
    "INVALID_INPUT": 422,
    "SEARCH_INTERRUPTED": 504,
    "ID_CONFLICT": 409,
    "DATA_ERROR": 503,
    "UNAVAILABLE": 503,
    "INTERNAL": 500,
    "SAVE_FAILED": 500,
}


class SmartRouteGateway:
    """Bo dieu phoi Gateway N1: giu phien chat, ket noi Gemini + Goong Maps + C++ Core."""

    def __init__(self) -> None:
        load_env()
        self.llm = LlmClient()
        self.maps = MapsClient()
        self.browser = PlaceBrowser(self.maps)
        self.sessions: dict[str, dict[str, Any]] = {}
        self.plans: dict[tuple[str, str], tuple[dict, dict, dict, list]] = {}

    def health(self) -> tuple[int, dict[str, Any]]:
        core_ok = Path(find_core_exe()).is_file()
        return (200 if core_ok else 503), {
            "status": "OK" if core_ok else "UNAVAILABLE",
            "core_found": core_ok,
            "h2": os.getenv("SR_H2", "ON").upper() != "OFF" and core_ok,
            "model": self.llm.model,
            "gemini_configured": bool(self.llm.api_key),
            "goong_configured": bool(self.maps.api_key),
        }

    def config(self) -> tuple[int, dict[str, Any]]:
        return 200, {
            "traffic_configured": bool(os.getenv("TOMTOM_API_KEY", "").strip()),
            "goong_maptiles_key": self.maps.maptiles_key,
            "gemini_configured": bool(self.llm.api_key),
            "goong_configured": bool(self.maps.api_key),
        }

    def sample(self) -> tuple[int, dict[str, Any]]:
        path = FIXTURE_DIR / "plan_ok_input.json"
        if not path.is_file():
            return 404, {"status": "ERROR", "code": "DATA_ERROR", "message": "Khong tim thay file mau"}
        sample = json.loads(path.read_text(encoding="utf-8"))
        sample["sample"] = True
        sample["request"]["time_minutes"] = 240  # Đủ thời gian thử cả hai phương tiện.
        return 200, sample

    def parse(self, data: dict[str, Any]) -> tuple[int, dict[str, Any]]:
        text = str(data.get("text") or data.get("message") or "").strip()
        if not text:
            return 422, {"status": "ERROR", "code": "INVALID_INPUT", "message": "Thieu noi dung yeu cau"}
        sid = str(data.get("session_id") or "default")
        prev = self.sessions.get(sid)
        req = self.llm.parse_request(text, prev)
        # Hai goi y co san tren giao dien deu yeu cau du ca hai loai diem.
        tags = data.get("required_interests")
        if tags in (["cafe", "checkin"], ["food", "culture"]):
            req.update(dish="", venue="", area="")
            req["categories"] = [dict(tag=t) for t in tags]
            req["required_interests"] = tags
            req["preferred_interests"] = []
            req["max_stops"] = max(2, req["max_stops"])
        start = data.get("start")
        if start is not None:
            lat, lng = float(start["lat"]), float(start["lng"])
            if not (-90 <= lat <= 90 and -180 <= lng <= 180):
                raise ValueError("Tọa độ xuất phát không hợp lệ")
            geo = {"lat": lat, "lng": lng, "label": str(start.get("label") or f"Điểm đã chọn ({lat:.5f}, {lng:.5f})")[:240]}
        else:
            if prev and prev["start_label"] == req["start_label"]:
                geo = {"lat": prev["start_lat"], "lng": prev["start_lng"], "label": prev["start_label"], "place_id": prev.get("start_place_id")}
            else:
                geo = self.maps.geocode(req["start_label"])
        if not geo:
            return 422, {
                "status": "ERROR",
                "code": "INVALID_INPUT",
                "message": f"Khong tim thay toa do cho: {req['start_label']}",
            }
        req["start_place_id"] = (start.get("place_id") if start else geo.get("place_id"))
        req["start_lat"] = geo["lat"]
        req["start_lng"] = geo["lng"]
        req["start_label"] = geo["label"]
        req["vehicle"] = data.get("vehicle") or (prev or {}).get("vehicle", "bike")
        if req["vehicle"] not in SPEED:
            raise ValueError("Hãy chọn xe máy, ô tô hoặc đi bộ.")
        req["transport_mode"] = req.get("transport_mode", "MOTORBIKE")
        if "destination" in data:
            req["destination"]=data["destination"]
        elif req.get("destination_label"):
            label=req["destination_label"]
            if prev and (prev.get("destination") or {}).get("label")==label:
                req["destination"]=prev["destination"]
            else:
                end=self.maps.geocode(label)
                if not end: raise ValueError("Khong tim thay diem den")
                req["destination"]={"label":label,"lat":end["lat"],"lng":end["lng"]}
        elif prev and "destination" in prev:
            req["destination"]=prev["destination"]
        self.sessions[sid] = req
        return 200, {"status": "OK", "request": req}

    def plan(self, data: dict[str, Any]) -> tuple[int, dict[str, Any]]:
        req = normalize_request(data["request"])
        vehicle = data.get("vehicle") or req.get("vehicle", "bike")
        mode_to_vehicle = {"WALK":"walk", "MOTORBIKE":"bike", "CAR":"car",
                           "BICYCLE":"walk", "PUBLIC_TRANSPORT":"car"}
        req["transport_mode"] = str(req.get("transport_mode", "MOTORBIKE")).upper()
        if req["transport_mode"] not in mode_to_vehicle:
            raise ValueError("transport_mode không được hỗ trợ.")
        if not data.get("vehicle"):
            vehicle = mode_to_vehicle[req["transport_mode"]]
        if vehicle not in SPEED:
            raise ValueError("Hãy chọn xe máy, ô tô hoặc đi bộ.")
        req["vehicle"] = vehicle
        places = data.get("places")
        travel_minutes = data.get("travel_minutes")

        radius = req["max_distance_km"]
        if places is None:
            tags = list(dict.fromkeys(req.get("required_interests", []) + req.get("preferred_interests", [])))
            for meal in req.get("meal_windows", []):
                if meal["tag"] not in tags:
                    tags.append(meal["tag"])
            dish, venue = req.get("dish", ""), req.get("venue", "")
            if dish and "food" not in req["required_interests"]:
                req["required_interests"].append("food")
                req["preferred_interests"] = [t for t in req["preferred_interests"] if t != "food"]
                if "food" not in tags:
                    tags.insert(0, "food")
            if venue and not req.get("radius_explicit"):
                # Tim dung quan dich du nam ngoai ban kinh mac dinh.
                radius = max(40, radius)
            places = self.maps.search_candidates(
                dish=dish, venue=venue, area=req.get("area", ""),
                center_lat=req["start_lat"],
                center_lng=req["start_lng"],
                tags=tags,
                radius_km=radius,
                limit=50,
                dietary_restrictions=req.get("dietary_restrictions", []),
                categories=req.get("categories", []),
            )

            if places and req["budget_mode"] == "STRICT":
                return 200, {"status": "FALLBACK", "reason": "PRICE_UNVERIFIED", "request": req,
                             "message": "Các địa điểm tìm được chỉ có giá ước tính. Hãy thử ngân sách linh hoạt."}

        excluded_ids = data.get("exclude_ids") or []
        planning_request = dict(req, max_distance_km=radius)
        selected = select_candidates(planning_request, [p for p in places if p["id"] not in excluded_ids])

        groups=required_groups(req.get("categories",[]),selected)
        missing=[i for i,group in enumerate(groups) if not group]
        if missing:
            return 200, {"status":"FALLBACK","reason":"MISSING_REQUIRED_PLACE","request":req,
                         "missing_intents":[req["categories"][i] for i in missing],
                         "message":"Chưa tìm đủ địa điểm cho từng nhu cầu. Thử đổi tên món/quán, khu vực hoặc bán kính."}

        if not selected and req.get("min_rating") is not None and places and all(p.get("rating") is None for p in places):
            return 200, {"status": "FALLBACK", "reason": "RATING_UNKNOWN", "request": req,
                         "message": "Chưa có dữ liệu đánh giá sao. Bạn có thể thử bỏ điều kiện số sao."}

        specific = bool(req.get("dish") or req.get("venue"))
        if specific and not any(p.get("specific") for p in selected):
            target = " ".join(filter(None, [req.get("dish"), req.get("venue"), req.get("area")]))
            return 200, {"status": "FALLBACK", "reason": "NO_MATCH", "request": req,
                         "message": f"Chưa tìm thấy {target} phù hợp. Thử đổi tên quán, vị trí hoặc bán kính."}

        if data.get("sample") and travel_minutes and vehicle != "bike":
            ratio = SPEED["bike"] / SPEED[vehicle]
            travel_minutes = [dict(e, minutes=math.ceil(e["minutes"] * ratio), estimated=True)
                              if e["status"] == "OK" else e for e in travel_minutes]
        cached = any(p.get("cached") for p in selected)
        if travel_minutes is None:
            travel_minutes = self.maps.distance_matrix(
                start_lat=req["start_lat"],
                start_lng=req["start_lng"],
                places=selected+([dict(id="END",lat=req["destination"]["lat"],lng=req["destination"]["lng"])] if req.get("destination") else []),
                vehicle=vehicle, offline=cached,
            )

        distance_basis=None
        if req["optimize_distance"] and selected:
            distances,distance_basis=distance_edges(req,selected,travel_minutes)
            planning_request["distance_edges"]=distances
        else:
            planning_request["optimize_distance"]=False

        def compute(pool):
            ids = {p["id"] for p in pool} | {"START"}
            if req.get("destination"): ids.add("END")
            edges = [e for e in travel_minutes if e["from"] in ids and e["to"] in ids]
            pool_request=dict(planning_request)
            pool_groups=[[pid for pid in group if pid in ids] for group in groups]
            if any(not group for group in pool_groups):
                return {"status":"FALLBACK","reason":"MISSING_REQUIRED_PLACE"}
            pool_request["required_place_groups"]=pool_groups
            result = run_plan({"request": pool_request, "places": pool, "travel_minutes": edges},
                              provider=str(data.get("provider") or "matrix"))
            return dict(result.body)

        by_id = {p["id"]: p for p in selected}
        def finish(route):
            route["request"] = req
            if cached:
                route.setdefault("warnings", []).append("Goong đang giới hạn tra cứu. Có sử dụng địa điểm đã lưu.")
            if any(e.get("estimated") for e in travel_minutes):
                name = {"walk": "Đi bộ", "bike": "Xe máy", "car": "Ô tô"}[vehicle]
                note = f"{name} ước tính theo tốc độ {SPEED[vehicle]} km/h, chưa tính tình hình giao thông."
                route.setdefault("warnings", []).append(note)
            if route.get("status") != "OK":
                return
            labels=assign_intents(route["stops"],groups)
            route["distance_basis"]=distance_basis
            if distance_basis=="GEOGRAPHIC_ESTIMATE":
                route.setdefault("warnings",[]).append("Quãng đường tối ưu đang ước tính theo tọa độ; chưa phải km đường bộ.")
            for stop in route["stops"]:
                if stop["id"] in labels:
                    stop["intent_index"]=labels[stop["id"]]
                    stop["intent"]=req["categories"][labels[stop["id"]]]
                if req.get("venue") and req.get("dish") and by_id[stop["id"]].get("specific"):
                    if not all(w in search_words(stop["name"]) for w in search_words(req["dish"])):
                        route.setdefault("warnings", []).append(f"Chưa xác nhận {stop['name']} có bán {req['dish']}.")
                stop["place_id"] = by_id[stop["id"]].get("place_id",stop["id"])
                stop["address"] = by_id[stop["id"]].get("address", "")
            if route.get("exhaustive"):
                pid = "plan_" + uuid.uuid4().hex[:12]
                route["plan_id"] = pid
                self.plans[(str(data.get("session_id") or "default"), pid)] = (route, req, by_id, travel_minutes)
            if data.get("travel_minutes") is None:
                points = [(req["start_lat"], req["start_lng"])]
                points.extend((s["lat"], s["lng"]) for s in route["stops"])
                if req.get("destination"): points.append((req["destination"]["lat"],req["destination"]["lng"]))
                route.update(self.maps.route_lines(points, vehicle))

        body = compute(selected)
        choices = [body]
        if data.get("places") is None and body.get("status") == "OK":
            # Dung lai ma tran. Moi lan doi mot diem, van kiem tra bang loi C++.
            excluded = set()
            for _ in range(3):
                stops = choices[-1]["stops"]
                change = next((s for s in stops if by_id[s["id"]].get("specific")), stops[0])
                excluded.add(change["id"])
                pool = [p for p in selected if p["id"] not in excluded]
                if not pool or (specific and not any(p.get("specific") for p in pool)):
                    break
                other = compute(pool)
                if other.get("status") != "OK":
                    break
                choices.append(other)
            if req["max_stops"] == 1 and not req["optimize_distance"]:
                choices.sort(key=lambda r: r["stops"][0]["travel_minutes"])
        with ThreadPoolExecutor(max_workers=4) as executor:
            list(executor.map(finish, choices))
        body = choices[0]
        body["alternatives"] = choices[1:]
        if data.get("places") is None:
            body["search_results"] = places
            body["search_summary"] = {"requested": 50, "received": len(places),
                                      "planner_candidates": len(selected),
                                      "target_met": len(places) >= 30}
            if len(places) < 30:
                body.setdefault("warnings", []).append(
                    f"Chỉ tìm được {len(places)} địa điểm có đủ tên, địa chỉ và tọa độ phù hợp; mục tiêu là 30–50.")
        status = body.get("status", "ERROR")
        if status == "OK" and data.get("session_id") and data.get("places") is None:
            self.sessions[str(data["session_id"])] = req
        code = body.get("code", status) if status == "ERROR" else status
        return HTTP_CODE.get(code, 200 if status != "ERROR" else 500), body

    def chat(self, data: dict[str, Any]) -> tuple[int, dict[str, Any]]:
        msg = str(data.get("message") or data.get("text") or "").strip()
        if not msg:
            return 422, {"status": "ERROR", "code": "INVALID_INPUT", "message": "Thieu tin nhan"}
        st, parsed = self.parse(data)
        if st != 200:
            return st, parsed
        pst, plan_body = self.plan({"session_id": data.get("session_id"), "request": parsed["request"], "exclude_ids": data.get("exclude_ids")})
        if plan_body.get("status") == "OK":
            names = " → ".join(s["name"] for s in plan_body["stops"])
            answer = f"Gợi ý đầu tiên: {names}. Tổng thời gian {plan_body['total_min']} phút."
            if plan_body["alternatives"]:
                answer += " Mở Lộ trình và bấm Tiếp để xem phương án khác."
        else:
            answer = plan_body.get("message") or "Chưa tìm được lộ trình phù hợp."
        return pst, {
            "status": plan_body.get("status", "OK"),
            "answer": answer,
            "request": plan_body["request"],
            "route": plan_body,
            "plan_id": plan_body.get("plan_id"),
        }

    def draft(self, data):
        key = (str(data.get("session_id") or "default"), str(data.get("plan_id", "")))
        if key not in self.plans:
            raise ValueError("Lộ trình không thuộc phiên này.")
        return 200, manual.preview(*self.plans[key], data)

    def save(self, data: dict[str, Any]) -> tuple[int, dict[str, Any]]:
        """Chi cho phep luu sau buoc 6 va co xac nhan tuong minh (confirmed=True)."""
        if data.get("confirmed") is not True or not data.get("plan_id"):
            return 422, {
                "status": "ERROR",
                "code": "INVALID_INPUT",
                "message": "Can xac nhan nguoi dung (confirmed=true) va plan_id hop le",
            }
        pid = (str(data.get("session_id") or "default"), str(data["plan_id"]))
        if pid not in self.plans:
            return 422, {
                "status": "ERROR",
                "code": "INVALID_INPUT",
                "message": "plan_id khong ton tai trong phien hien tai",
            }
        plan_ok, req, _, _ = self.plans[pid]
        payload = build_save_payload(plan_ok, req)
        HISTORY_FILE.parent.mkdir(parents=True, exist_ok=True)
        res = run_save(payload, str(HISTORY_FILE))
        body = res.body
        status = body.get("status", "ERROR")
        code = body.get("code", status) if status == "ERROR" else status
        return HTTP_CODE.get(code, 200 if status != "ERROR" else 500), body

    def history(self) -> tuple[int, dict[str, Any]]:
        if not HISTORY_FILE.is_file():
            return 200, {"status": "OK", "items": []}
        items = []
        for line in HISTORY_FILE.read_text(encoding="utf-8").splitlines():
            s = line.strip()
            if not s:
                continue
            try:
                items.append(json.loads(s))
            except json.JSONDecodeError:
                continue
        return 200, {"status": "OK", "items": items}


GATEWAY = SmartRouteGateway()


class RequestHandler(BaseHTTPRequestHandler):
    def _send_json(self, status_code: int, payload: dict[str, Any]) -> None:
        raw = json.dumps(payload, ensure_ascii=False).encode("utf-8")
        self.send_response(status_code)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS")
        self.send_header("Access-Control-Allow-Headers", "Content-Type")
        self.send_header("Content-Length", str(len(raw)))
        self.end_headers()
        self.wfile.write(raw)

    def _send_file(self, file_path: Path) -> None:
        if not file_path.resolve().is_relative_to(WEB_DIR.resolve()) or not file_path.is_file():
            self._send_json(404, {"status": "ERROR", "code": "NOT_FOUND", "message": "Khong tim thay tep"})
            return
        mime, _ = mimetypes.guess_type(str(file_path))
        data = file_path.read_bytes()
        self.send_response(200)
        self.send_header("Content-Type", (mime or "application/octet-stream") + "; charset=utf-8")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def do_OPTIONS(self) -> None:
        self._send_json(200, {"status": "OK"})

    def do_GET(self) -> None:
        path = urlparse(self.path).path
        if path.startswith("/api/v1/traffic/"):
            try:
                status, body, cache = traffic.fetch_tile(path)
            except ValueError:
                self._send_json(400, {"status": "ERROR", "message": "Ô bản đồ không hợp lệ."})
                return
            if status != 200:
                self._send_json(status, {"status": "ERROR", "message": body})
                return
            self.send_response(200)
            self.send_header("Content-Type", "image/png")
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", cache)
            self.send_header("Cross-Origin-Resource-Policy", "same-origin")
            self.end_headers()
            try:
                self.wfile.write(body)
            except ConnectionError:
                # Trình duyệt hủy ô đang tải khi kéo hoặc thu phóng bản đồ.
                return
        elif path == "/api/v1/health":
            self._send_json(*GATEWAY.health())
        elif path == "/api/v1/config":
            self._send_json(*GATEWAY.config())
        elif path == "/api/v1/sample":
            self._send_json(*GATEWAY.sample())
        elif path == "/api/v1/history":
            self._send_json(*GATEWAY.history())
        elif path == "/api/v1/drafts":
            try:
                self._send_json(200, manual.run_commands([{"op":"draft.list"}])[0])
            except (OSError, RuntimeError, ValueError):
                self._send_json(503, {"status":"ERROR","message":"Không đọc được danh sách bản nháp."})
        else:
            rel = "index.html" if path in ("/", "") else path.lstrip("/")
            self._send_file(WEB_DIR / rel)

    def do_POST(self) -> None:
        path = urlparse(self.path).path
        try:
            length = int(self.headers.get("Content-Length", "0"))
            if not 0 < length <= 2000000:
                raise ValueError("invalid request length")
            if self.headers.get_content_type() != "application/json":
                raise ValueError("expected application/json")
            raw = self.rfile.read(length).decode("utf-8") if length > 0 else "{}"
            data = json.loads(raw)
            if not isinstance(data, dict):
                raise ValueError("Expected JSON object")
        except Exception:
            self._send_json(422, {"status": "ERROR", "code": "INVALID_INPUT", "message": "JSON khong hop le"})
            return

        try:
            if path == "/api/v1/manual-bookmarks":
                with GATEWAY.maps.cache.lock:
                    rows=GATEWAY.maps.cache.db.execute("SELECT data FROM bookmarks").fetchall()
                self._send_json(200,{"items":[json.loads(row[0]) for row in rows]})
            elif path == "/api/v1/manual":
                if data.get("op")=="draft.import" and not GATEWAY.health()[1]["h2"]:
                    raise manual.ManualError("UNAVAILABLE")
                self._send_json(200,manual.dispatch(GATEWAY,data))
            elif path in ("/api/v1/chat","/api/v1/plan","/api/v1/parse","/api/v1/draft","/api/v1/save") and not GATEWAY.health()[1]["h2"]:
                self._send_json(503,{"status":"ERROR","message":"Chế độ gợi ý đang tắt."})
            elif path == "/api/v1/manual-directions":
                vehicle = {"MOTORBIKE": "bike", "CAR": "car", "WALK": "walk"}[data["transport"]]
                points = data["points"]
                if not isinstance(points, list) or not 2 <= len(points) <= 22:
                    raise ValueError("Invalid number of points")
                waypoints = []
                for point in points:
                    lat, lng = float(point["lat"]), float(point["lng"])
                    if not (-90 <= lat <= 90 and -180 <= lng <= 180):
                        raise ValueError("Invalid coordinates")
                    waypoints.append((lat, lng))
                result = GATEWAY.maps.route_lines(waypoints, vehicle)
                if data.get("navigation") is True and not result.get("navigation"):
                    from gateway.navigation import describe
                    result["navigation"] = describe(GATEWAY.maps, waypoints, vehicle)
                self._send_json(200, result)
            elif path == "/api/v1/manual-lookup":
                # Tim ung vien de nguoi dung chon, khong sua lich hay danh muc.
                text = data["text"]
                if not isinstance(text, str) or not 1 <= len(text.strip()) <= 200:
                    raise ValueError("Invalid search text")
                bias = None
                if "lat" in data or "lng" in data:
                    lat, lng = float(data["lat"]), float(data["lng"])
                    if not (-90 <= lat <= 90 and -180 <= lng <= 180):
                        raise ValueError("Invalid coordinates")
                    bias = lat, lng
                visit_day = None
                if "date" in data:
                    from datetime import date
                    visit_day = date.fromisoformat(data["date"])
                result = manual.lookup(GATEWAY.maps, text.strip(), bias)
                if result is None:
                    self._send_json(503, {"status": "ERROR", "code": "MAP_UNAVAILABLE",
                                         "message": "Chưa tra được địa điểm. Bạn có thể nhập tọa độ thủ công."})
                else:
                    for item in result["items"]:
                        if visit_day:
                            item["visit"] = GATEWAY.maps.visit_info(item, visit_day, result["provider"])
                        item.pop("tomtom_hours", None)
                    self._send_json(200, result)
            elif path == "/api/v1/place-info":
                if data.get("source") == "map":
                    self._send_json(200, resolve_map_point(GATEWAY.maps,data))
                elif data.get("source") == "google":
                    self._send_json(200, google_info(data))
                else:
                    self._send_json(200, goong_info(GATEWAY.maps, data.get("place_id")))
            elif path == "/api/v1/google-search":
                self._send_json(200, google_search(str(data.get("text",""))))
            elif path == "/api/v1/places":
                self._send_json(200, GATEWAY.browser.search(data))
            elif path == "/api/v1/bookmark":
                self._send_json(200, GATEWAY.browser.bookmark(data))
            elif path == "/api/v1/suggest":
                result = GATEWAY.browser.search(dict(data, mode="search", coordinates_only=True))
                result["items"] = [p for p in result["items"]
                                   if isinstance(p.get("lat"), (int, float))
                                   and isinstance(p.get("lng"), (int, float))]
                self._send_json(200, {"status":"OK", **result})
            elif path == "/api/v1/parse":
                self._send_json(*GATEWAY.parse(data))
            elif path == "/api/v1/plan":
                self._send_json(*GATEWAY.plan(data))
            elif path == "/api/v1/chat":
                self._send_json(*GATEWAY.chat(data))
            elif path == "/api/v1/draft":
                self._send_json(*GATEWAY.draft(data))
            elif path == "/api/v1/save":
                self._send_json(*GATEWAY.save(data))
            else:
                self._send_json(404, {"status": "ERROR", "code": "NOT_FOUND", "message": "Endpoint khong ton tai"})
        except manual.ManualError as ex:
            self._send_json({"STALE":409,"NOT_FOUND":404,"LOST":503}.get(ex.code,422), {"status":"ERROR","code":ex.code,"message":str(ex)})
        except MapRateLimit as ex:
            self._send_json(429, {"status": "ERROR", "code": "MAP_RATE_LIMIT", "message": str(ex)})
        except (KeyError, ValueError, TypeError) as ex:
            self._send_json(422, {"status": "ERROR", "code": "INVALID_INPUT", "message": str(ex)})
        except Exception as ex:
            self._send_json(500, {"status": "ERROR", "code": "INTERNAL", "message": str(ex)})


def main() -> None:
    port = int(os.getenv("GATEWAY_PORT", "8000"))
    server = ThreadingHTTPServer(("0.0.0.0", port), RequestHandler)
    print(f"[SmartRoute N1] Dang chay tai http://127.0.0.1:{port} (Ctrl+C de dung)")
    server.serve_forever()


if __name__ == "__main__":
    main()

