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
import threading
import time
import traceback
import uuid
import re
from collections import deque
from concurrent.futures import ThreadPoolExecutor
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from typing import Any
import urllib.error
from urllib.parse import urlparse

# Cho phep chay truc tiep: python gateway/app.py hoac python -m gateway.app
if __package__ in (None, ""):
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from gateway.core import build_save_payload, find_core_exe, run_plan, run_save
from gateway.llm import GeminiUnavailable, LlmClient
from gateway import manual, traffic, activities
from gateway.maps import TAG_TO_QUERY, SPEED, MapsClient, MapRateLimit, in_hcmc, search_words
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


def log_request_failure(path: str, error: Exception) -> None:
    # Chi ghi vi tri va loai loi, khong ghi noi dung chat, URL nha cung cap hay khoa.
    frames = traceback.extract_tb(error.__traceback__)
    relevant = [
        f"{Path(frame.filename).name}:{frame.lineno}:{frame.name}"
        for frame in frames if Path(frame.filename).parent.name == "gateway"
    ]
    causes = []
    current = error
    for _ in range(4):
        if current is None:
            break
        status = getattr(current, "code", None)
        kind = type(current).__name__
        causes.append(f"{kind}({status})" if type(status) is int else kind)
        current = current.__cause__
    print(f"[gateway] {path} {' -> '.join(causes)} {' / '.join(relevant)}",
          file=sys.stderr, flush=True)


CATEGORY_ALIASES = {
    "food": ["quán ăn", "nhà hàng", "quán cơm", "bún bò", "phở", "hủ tiếu"],
    "cafe": ["quán cà phê", "coffee", "trà sữa", "cà phê"],
    "history": ["bảo tàng", "di tích", "museum"],
    "nature": ["công viên", "park"],
    "shopping": ["trung tâm thương mại", "siêu thị", "shopping mall"],
    "entertainment": ["rạp chiếu phim", "cinema", "khu vui chơi"],
}

HCMC_DISTRICTS = {
    "thu duc": "Thủ Đức",
    "tp thu duc": "Thủ Đức",
    "thanh pho thu duc": "Thủ Đức",
    "binh thanh": "Bình Thạnh",
    "go vap": "Gò Vấp",
    "phu nhuan": "Phú Nhuận",
    "tan binh": "Tân Bình",
    "tan phu": "Tân Phú",
    "binh tan": "Bình Tân",
    "binh chanh": "Bình Chánh",
    "nha be": "Nhà Bè",
    "hoc mon": "Hóc Môn",
    "cu chi": "Củ Chi",
    "can gio": "Cần Giờ",
}

HCMC_CAMPUS_ANCHORS = [
    (
        ("ute", "hcmute", "spkt", "su pham ky thuat"),
        {
            "label": "Đại học Sư phạm Kỹ thuật TP.HCM, 1 Võ Văn Ngân, Thủ Đức, Hồ Chí Minh",
            "lat": 10.85063,
            "lng": 106.77191,
        },
    ),
    (
        ("bach khoa", "hcmut", "dh bk", "dh bach khoa"),
        {
            "label": "Đại học Bách Khoa TP.HCM, 268 Lý Thường Kiệt, Quận 10, Hồ Chí Minh",
            "lat": 10.77211,
            "lng": 106.65790,
        },
    ),
    (
        ("khtn", "hcmus", "khoa hoc tu nhien"),
        {
            "label": "Đại học Khoa học Tự nhiên TP.HCM, 227 Nguyễn Văn Cừ, Quận 5, Hồ Chí Minh",
            "lat": 10.76291,
            "lng": 106.68217,
        },
    ),
    (
        ("hutech",),
        {
            "label": "Đại học Công nghệ TP.HCM (HUTECH), 475A Điện Biên Phủ, Bình Thạnh, Hồ Chí Minh",
            "lat": 10.80162,
            "lng": 106.71449,
        },
    ),
    (
        ("ueh", "kinh te tp hcm", "kinh te tphcm"),
        {
            "label": "Đại học Kinh tế TP.HCM (UEH), 59C Nguyễn Đình Chiểu, Quận 3, Hồ Chí Minh",
            "lat": 10.78260,
            "lng": 106.69462,
        },
    ),
    (
        ("tdtu", "ton duc thang"),
        {
            "label": "Đại học Tôn Đức Thắng, 19 Nguyễn Hữu Thọ, Quận 7, Hồ Chí Minh",
            "lat": 10.73267,
            "lng": 106.69977,
        },
    ),
    (
        ("uit", "cong nghe thong tin thu duc"),
        {
            "label": "Đại học Công nghệ Thông tin (UIT), Khu phố 6, Linh Trung, Thủ Đức, Hồ Chí Minh",
            "lat": 10.87001,
            "lng": 106.80306,
        },
    ),
    (
        ("sgu", "dai hoc sai gon"),
        {
            "label": "Đại học Sài Gòn, 273 An Dương Vương, Quận 5, Hồ Chí Minh",
            "lat": 10.75992,
            "lng": 106.68226,
        },
    ),
    (
        ("nvh sinh vien", "nha van hoa sinh vien"),
        {
            "label": "Nhà Văn hóa Sinh viên TP.HCM, Khu đô thị ĐHQG, Thủ Đức, Hồ Chí Minh",
            "lat": 10.87513,
            "lng": 106.80072,
        },
    ),
]


def resolve_hcmc_anchor(label: str) -> dict[str, Any] | None:
    norm = " ".join(search_words(label))
    if not norm:
        return None
    for keys, anchor in HCMC_CAMPUS_ANCHORS:
        for key in keys:
            if re.search(rf"\b{re.escape(key)}\b", norm):
                return dict(anchor)
    return None


def normalize_hcmc_district(value: str) -> str:
    norm = " ".join(search_words(value))
    m = re.fullmatch(r"(?:quan|q) ?(1[0-2]|[1-9])", norm)
    if m:
        return "Quận " + m.group(1)
    return HCMC_DISTRICTS.get(norm, "")


def normalize_drinks(req):
    # Do uong co the bi AI ghi dong thoi vao dish va nhom cafe.
    drinks = {"tra sua":"trà sữa", "ca phe":"cà phê", "cafe":"cà phê",
              "sinh to":"sinh tố", "nuoc ep":"nước ép", "tra dao":"trà đào"}
    dish = " ".join(search_words(req.get("dish") or ""))
    queries = req.setdefault("queries", {})
    food = " ".join(search_words(queries.get("food","")))
    beverage = dish if dish in drinks else food
    if beverage not in drinks:
        return
    queries["cafe"] = drinks[beverage]
    if dish in drinks:
        req["dish"] = ""
    if food in drinks:
        queries.pop("food")
    if not req.get("dish") and not queries.get("food") and not req.get("meal_windows"):
        for field in ("required_interests","visit_order","replace_tags","keep_tags"):
            if field in req:
                values = ["cafe" if tag=="food" else tag for tag in req[field]]
                req[field] = list(dict.fromkeys(values))
        for field in ("targets","areas"):
            if "food" in req.get(field,{}):
                req[field].setdefault("cafe",req[field].pop("food"))
    if "cafe" not in req["required_interests"]:
        req["required_interests"].append("cafe")
    req["preferred_interests"] = [tag for tag in req.get("preferred_interests",[]) if tag!="cafe"]


class SmartRouteGateway:
    """Bo dieu phoi Gateway N1: giu phien chat, ket noi Gemini + Goong Maps + C++ Core."""

    def __init__(self) -> None:
        load_env()
        self.llm = LlmClient()
        self.maps = MapsClient()
        self.browser = PlaceBrowser(self.maps)
        self.last_routes = {}
        self.sessions: dict[str, dict[str, Any]] = {}
        self.plans: dict[tuple[str, str], tuple[dict, dict, dict, list]] = {}

    def health(self) -> tuple[int, dict[str, Any]]:
        core_ok = manual.executable().is_file()
        return (200 if core_ok else 503), {
            "status": "OK" if core_ok else "UNAVAILABLE",
            "core_found": core_ok,
            "h2":Path(find_core_exe()).is_file() and os.getenv("SR_H2","ON")!="OFF",
            "model": self.llm.model,
            "haiku_configured": bool(self.llm.haiku_key),
            "fallback_model": self.llm.haiku_model if self.llm.haiku_key else None,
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
        # Them hai diem mo phong de co the chon phuong an khac tren Web.
        for point in list(sample["places"]):
            extra = dict(point, id=point["id"]+"B", name=point["name"]+" B",
                         lat=point["lat"]+0.001)
            for other in [*sample["places"], {"id":"START"}]:
                sample["travel_minutes"].append({"from":other["id"],"to":extra["id"],
                                                  "status":"OK","minutes":20})
                if other["id"]!="START":
                    sample["travel_minutes"].append({"from":extra["id"],"to":other["id"],
                                                      "status":"OK","minutes":20})
            sample["places"].append(extra)
        return 200, sample

    def parse(self, data: dict[str, Any]) -> tuple[int, dict[str, Any]]:
        text = str(data.get("text") or data.get("message") or "").strip()
        if not text:
            return 422, {"status": "ERROR", "code": "INVALID_INPUT", "message": "Thieu noi dung yeu cau"}
        sid = str(data.get("session_id") or "default")
        prev = self.sessions.get(sid)
        words = " ".join(search_words(text))
        if re.fullmatch(r"(?:(?:cho )?(?:minh|toi) )?xem lai (?:lich trinh|lich|lo trinh)(?: moi| vua roi)?(?: nhe)?",words):
            if sid in self.last_routes:
                return 200, {"status":"OK","request":self.last_routes[sid]["request"],"repeat":True}
        try:
            req = self.llm.parse_request(text, prev)
        except (TypeError,ValueError,OverflowError):
            return 422, {"status":"ERROR", "code":"INVALID_INPUT",
                         "message":"Chưa đọc được giờ, số người hoặc ngân sách. Bạn có thể ghi rõ các con số không?"}
        if req.get("intent") == "repeat" and sid in self.last_routes:
            return 200, {"status":"OK", "request":self.last_routes[sid]["request"], "repeat":True}
        if req.get("intent") == "new":
            prev = None
        if req.get("favorite_tags") and not req.get("preferred_interests") and not req.get("required_interests"):
            req["preferred_interests"] = list(req["favorite_tags"])
        if req.get("intent") == "edit" and prev and prev.get("visit_order"):
            if set(prev["visit_order"]) == set(req["required_interests"]) and not req.get("visit_order"):
                req["visit_order"] = prev["visit_order"]

        cinema = re.search(r"\b(?:xem phim|coi phim|rap (?:chieu )?phim) (?:o |tai )?(?:(?:quan |q ?)(1[0-2]|[1-9])|(thu duc|binh thanh|go vap|phu nhuan|tan binh|tan phu|binh tan|binh chanh|nha be|hoc mon|cu chi|can gio))\b", words)
        if cinema:
            req["cinema_area"] = ("Quận " + cinema.group(1)) if cinema.group(1) else HCMC_DISTRICTS[cinema.group(2)]
            if "entertainment" not in req["required_interests"]:
                req["required_interests"].append("entertainment")
            req["preferred_interests"] = [t for t in req["preferred_interests"] if t != "entertainment"]
            # Chi rang buoc thu tu neu cac chang duoc noi ro trong cau.
            stages = re.split(r"\b(?:sau do|roi|tiep theo)\b", words)
            order = []
            for stage in stages:
                if "phim" in stage:
                    order.append("entertainment")
                elif "cong vien" in stage:
                    order.append("nature")
                elif re.search(r"\b(?:di an|an trua|an toi|an uong|an)\b", stage):
                    order.append("food")
            if len(order) >= 2 and len(set(order)) == len(order) and set(order) == set(req["required_interests"]):
                req["visit_order"] = order
        norm_cinema_area = normalize_hcmc_district(req.get("cinema_area", ""))
        if norm_cinema_area:
            req["cinema_area"] = norm_cinema_area
        else:
            req.pop("cinema_area", None)
        # Giu ten rieng sau loai dia diem khi AI chi giu lai tu khoa chung.
        promenade = re.search(r"\bphố đi bộ\s+([^,.;!?]+?)(?=\s+(?:rồi|sau đó|lúc|vào|ở|tại|và|trong|với)\b|[,.;!?]|$)",text,re.I)
        if promenade and "checkin" in req.get("required_interests",[]):
            req.setdefault("targets",{}).setdefault("checkin","Phố đi bộ " + promenade.group(1).strip())
        if req.get("venue") and req.get("targets"):
            for tag, name in req["targets"].items():
                if tag != "food" and set(search_words(req["venue"])).issubset(search_words(name)):
                    req["venue"] = ""
                    break
        # Khong ghe lai chinh diem xuat phat neu AI lỡ dua start_label vao targets.
        start_words = set(search_words(req.get("start_label", "")))
        if start_words and req.get("targets"):
            dup_tags = []
            for tag, tname in list(req["targets"].items()):
                tw = set(search_words(tname))
                if len(tw) >= 2 and (tw <= start_words or start_words <= tw):
                    if not re.search(rf"\b(?:ghe|tham quan|den|toi|ra)\s+{re.escape(' '.join(search_words(tname)))}\b", words):
                        dup_tags.append(tag)
            for tag in dup_tags:
                req["targets"].pop(tag, None)
                if len(req.get("required_interests", [])) > 1:
                    req["required_interests"] = [t for t in req["required_interests"] if t != tag]
                    req["visit_order"] = [t for t in req.get("visit_order", []) if t != tag]
                    req["min_stops"] = min(req["min_stops"], max(1, len(req["required_interests"])))
                    req["max_stops"] = max(req["min_stops"], min(req["max_stops"], len(req["required_interests"])))
        # Hai goi y co san tren giao dien deu yeu cau du ca hai loai diem.
        tags = data.get("required_interests")
        if tags in (["cafe", "checkin"], ["food", "culture"]):
            req.update(dish="", venue="", area="", cinema_area="", visit_order=[])
            req["required_interests"] = tags
            req["preferred_interests"] = []
            req["max_stops"] = max(2, req["max_stops"])
        start = data.get("start")
        if start is not None:
            req["start_label"] = start.get("label") or "Điểm đã chọn"
        # Giữ ga quốc nội thành điểm đón, tách khỏi địa danh xuất phát.
        if re.search(r"\b(?:ghe|den|toi|qua) (?:nha )?ga quoc noi (?:san bay )?tan son nhat\b",words):
            req.setdefault("targets",{})["checkin"] = "Ga Quốc Nội Sân Bay Tân Sơn Nhất"
            if "checkin" not in req["required_interests"]:
                req["required_interests"].append("checkin")
            req["max_stops"] = max(req["max_stops"],len(req["required_interests"])) if len(req["required_interests"])<=4 else req["max_stops"]
            if "sau do di an pho" in words and set(req["required_interests"]) <= {"food","checkin"}:
                if "food" not in req["required_interests"]:
                    req["required_interests"].append("food")
                req["dish"] = "phở"
                req["max_stops"] = max(2,req["max_stops"])
                req["visit_order"] = ["checkin","food"]
        # Tran ngan sach va yeu cau gia da xac minh la hai dieu kien rieng.
        verified = re.search(r"\b(?:chi (?:dung|chon|nhan|lay) gia (?:da )?xac minh|gia phai (?:duoc |duoc da )?xac minh|khong (?:chap nhan|dung) gia uoc tinh)\b",words)
        estimated = re.search(r"\b(?:chap nhan|dong y|co the dung) gia uoc tinh\b",words)
        if verified:
            req["budget_mode"] = "STRICT"
        elif estimated:
            req["budget_mode"] = "FLEXIBLE"
        else:
            req["budget_mode"] = (prev or {}).get("budget_mode","FLEXIBLE")

        # Dia diem dung ten rieng va quang duong ngan cho bua an sau khi tham quan.
        if "thao cam vien" in words and re.search(r"\b(?:an trua|an com|di an)\b",words):
            req.setdefault("targets",{})["nature"] = "Thảo Cầm Viên"
            req["required_interests"] = list(dict.fromkeys([*req["required_interests"],"nature","food"]))
            req["max_stops"] = max(req["max_stops"],2)
            if set(req["required_interests"]) == {"nature","food"} and "roi" in words:
                req["visit_order"] = ["nature","food"]
            if "gan thao cam vien" in words:
                req["food_near_zoo"] = True
        elif prev and req.get("intent")=="edit" and req.get("targets",{}).get("nature")=="Thảo Cầm Viên":
            req["food_near_zoo"] = prev.get("food_near_zoo",False)
        normalize_drinks(req)
        question = activities.clarify(req)
        if question:
            if start is not None:
                req["start_lat"], req["start_lng"] = start["lat"], start["lng"]
            self.sessions[sid] = req
            return 200, {"status":"FALLBACK", "reason":"NEED_DETAILS", "message":question, "request":req}

        if start is not None:
            lat, lng = float(start["lat"]), float(start["lng"])
            if not (-90 <= lat <= 90 and -180 <= lng <= 180):
                raise ValueError("Tọa độ xuất phát không hợp lệ")
            if not in_hcmc(lat, lng):
                return 422, {
                    "status": "ERROR",
                    "code": "INVALID_INPUT",
                    "message": "Hiện SmartRoute chỉ hỗ trợ lập lịch trình trong phạm vi TP. Hồ Chí Minh.",
                }
            geo = {"lat": lat, "lng": lng, "label": str(start.get("label") or f"Điểm đã chọn ({lat:.5f}, {lng:.5f})")[:240]}
        else:
            if prev and "start_lat" in prev and prev["start_label"] == req["start_label"]:
                geo = {"lat": prev["start_lat"], "lng": prev["start_lng"], "label": prev["start_label"], "place_id": prev.get("start_place_id")}
            else:
                geo = resolve_hcmc_anchor(req["start_label"]) or self.maps.geocode(req["start_label"])
        if not geo:
            return 422, {
                "status": "ERROR",
                "code": "INVALID_INPUT",
                "message": f"Chưa tìm được điểm xuất phát {req['start_label']} trong phạm vi TP. Hồ Chí Minh. Bạn có thể ghi thêm tên đường và quận?",
            }
        if not in_hcmc(geo["lat"], geo["lng"]):
            return 422, {
                "status": "ERROR",
                "code": "INVALID_INPUT",
                "message": "Hiện SmartRoute chỉ hỗ trợ lập lịch trình trong phạm vi TP. Hồ Chí Minh.",
            }
        req["start_place_id"] = (start.get("place_id") if start else geo.get("place_id"))
        req["start_lat"] = geo["lat"]
        req["start_lng"] = geo["lng"]
        req["start_label"] = geo["label"]
        req["vehicle"] = data.get("vehicle") or (prev or {}).get("vehicle", "bike")
        if req["vehicle"] not in SPEED:
            raise ValueError("Hãy chọn xe máy, ô tô hoặc đi bộ.")
        try:
            normalize_request(req)
        except (ValueError,TypeError,OverflowError):
            return 422, {"status":"ERROR","code":"INVALID_INPUT",
                         "message":"Kiểm tra giờ đi, thời lượng 15–1440 phút, ngân sách và số điểm từ 1 đến 4."}
        self.sessions[sid] = req
        return 200, {"status": "OK", "request": req}

    def plan(self, data: dict[str, Any], retry_queries=None) -> tuple[int, dict[str, Any]]:
        req = normalize_request(data["request"])
        vehicle = data.get("vehicle") or req.get("vehicle", "bike")
        if vehicle not in SPEED:
            raise ValueError("Hãy chọn xe máy, ô tô hoặc đi bộ.")
        req["vehicle"] = vehicle
        places = data.get("places")
        travel_minutes = data.get("travel_minutes")

        radius = req["max_distance_km"]
        if vehicle == "walk" and not req.get("radius_explicit"):
            radius = min(radius, 3.0)
        places_from_maps = places is None
        excluded_ids = data.get("exclude_ids") or []
        locked = {}
        sid = str(data.get("session_id") or "default")
        if places_from_maps:
            normalize_drinks(req)
            if not all(k in req for k in ("start_lat","start_lng")):
                return 200, {"status":"FALLBACK","reason":"NEED_DETAILS","request":req,
                             "message":"Bạn muốn xuất phát từ đâu?"}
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
            previous = self.last_routes.get(sid)
            if previous and req.get("intent") == "edit" and not excluded_ids and previous["request"]["start_label"] == req["start_label"]:
                old = previous["request"]
                saved = self.plans.get((sid,previous.get("plan_id")))
                changed = set(req.get("replace_tags",[]))
                old_tags = set(old.get("required_interests",[]))
                if old_tags != set(req["required_interests"]):
                    changed.update(set(req["required_interests"]) - old_tags)
                for tag in tags:
                    for field in ("queries","areas","targets"):
                        if req.get(field,{}).get(tag) != old.get(field,{}).get(tag):
                            changed.add(tag)
                if req.get("dish") != old.get("dish") or req.get("venue") != old.get("venue"):
                    changed.add("food")
                if req.get("cinema_area") != old.get("cinema_area"):
                    changed.add("entertainment")
                if saved and req["departure_at"][:10] == old["departure_at"][:10]:
                    for stop in previous["stops"]:
                        place = saved[2][stop["id"]]
                        tag = place["tags"][0]
                        if tag in req.get("replace_tags",[]):
                            excluded_ids = [*excluded_ids, place["id"]]
                        if tag in tags and tag not in changed and (changed or tag in req.get("keep_tags",[]) or req["budget"] != old["budget"]):
                            locked[tag] = place
            # Tam tim kiem khac voi diem xuat phat tinh thoi gian di chuyen.
            district = req.get("cinema_area", "")
            center = {"lat": req["start_lat"], "lng": req["start_lng"]}
            if district and " ".join(search_words(district)) not in " ".join(search_words(req.get("start_label", ""))):
                center = self.maps.geocode(district + ", Hồ Chí Minh")
                if not center:
                    return 200, {"status":"FALLBACK", "reason":"NO_MATCH", "request":req, "message":f"Không xác định được {district}."}
            areas = dict(req.get("areas",{}))
            if district:
                areas.pop("entertainment",None)
            label_parts = req.get("start_label","").split(",")
            locality = label_parts[-2].strip() if len(label_parts)>=3 else ""
            places = self.maps.search_candidates(
                locality=locality, food_near_zoo=req.get("food_near_zoo",False),
                origin=(req["start_lat"],req["start_lng"]),
                queries={**req.get("queries",{}), **(retry_queries or {})}, areas=areas, locked=locked, targets=req.get("targets"),
                departure=req["departure_at"], excluded=excluded_ids,
                dish=dish, venue=venue, area=req.get("area", ""),
                center_lat=center["lat"],
                center_lng=center["lng"],
                tags=tags,
                radius_km=radius,
                cinema_area=district,
                limit=12,
            )

            # Dung AI loc/xep hang lai ung vien TomTom de uu tien quan co ten ro rang va dung dau tieng Viet.
            if places and any(str(p.get("place_id", "")).startswith("tomtom:") for p in places):
                reranked: list[dict[str, Any]] = []
                by_tag: dict[str, list[dict[str, Any]]] = {}
                for p in places:
                    t = (p.get("tags") or [""])[0]
                    by_tag.setdefault(t, []).append(p)
                for t, group in by_tag.items():
                    if len(group) >= 2 and any(str(p.get("place_id", "")).startswith("tomtom:") for p in group):
                        q_hint = req.get("targets", {}).get(t) or req.get("queries", {}).get(t) or (dish if t == "food" else "") or TAG_TO_QUERY.get(t, t)
                        group = self.llm.rerank_places(q_hint, group, tag=t, max_keep=len(group))
                    reranked.extend(group)
                if reranked:
                    places = reranked

            if not places:
                return 200, {"status":"FALLBACK","reason":"REQUIRED_MISSING","request":req,
                             "missing_tags":req["required_interests"],
                             "message":"Chưa tìm được địa điểm trong vùng đã chọn. Bạn muốn đổi khu vực hoặc mở rộng bán kính?"}
            if places and req["budget_mode"] == "STRICT" and not any(p.get("price") and p["price"]["source"]=="VERIFIED" for p in places):
                return 200, {"status": "FALLBACK", "reason": "PRICE_UNVERIFIED", "request": req,
                             "message": "Các địa điểm tìm được chỉ có giá ước tính. Hãy thử ngân sách linh hoạt."}

        planning_request = dict(req, max_distance_km=radius)
        selected = select_candidates(planning_request, [p for p in places if p["id"] not in excluded_ids])

        if places_from_maps and locked and not all(p in selected for p in locked.values()):
            return 200, {"status":"FALLBACK","reason":"REQUIRED_MISSING","request":req,
                         "message":"Điểm cần giữ nằm ngoài điều kiện mới. Bạn có muốn cho phép thay điểm đó?"}
        if places_from_maps and req.get("min_rating") is not None and places and all(p.get("rating") is None for p in places):
            return 200, {"status":"FALLBACK","reason":"RATING_UNKNOWN","request":req,
                         "message":"Chưa có dữ liệu đánh giá sao. Bạn có muốn bỏ điều kiện số sao?"}
        if places_from_maps and district and not any("entertainment" in p["tags"] for p in selected):
            return 200, {"status":"FALLBACK", "reason":"NO_MATCH", "request":req, "message":f"Chưa tìm thấy rạp phù hợp ở {district} trong phạm vi cho phép."}
        if not places_from_maps and not selected and req.get("min_rating") is not None and places and all(p.get("rating") is None for p in places):
            return 200, {"status": "FALLBACK", "reason": "RATING_UNKNOWN", "request": req,
                         "message": "Chưa có dữ liệu đánh giá sao. Bạn có thể thử bỏ điều kiện số sao."}

        specific = bool(req.get("dish") or req.get("venue"))
        if specific and not any(p.get("specific") for p in selected):
            target = " ".join(filter(None, [req.get("dish"), req.get("venue"), req.get("area")]))
            return 200, {"status": "FALLBACK", "reason": "NO_MATCH", "request": req,
                         "message": f"Chưa tìm thấy {target} phù hợp. Thử đổi tên quán, vị trí hoặc bán kính."}

        if places_from_maps:
            missing = [tag for tag in req["required_interests"]
                       if not any(tag in place["tags"] for place in selected)]
            if missing:
                tag = missing[0]
                target = req.get("targets",{}).get(tag) or req.get("queries",{}).get(tag) or TAG_TO_QUERY.get(tag,tag)
                return 200, {"status":"FALLBACK","reason":"REQUIRED_MISSING","request":req,
                             "missing_tags":missing,
                             "message":f"Chưa tìm được địa điểm phù hợp cho {target}. Bạn có thể ghi thêm địa chỉ hoặc đổi khu vực."}

        if data.get("sample") and travel_minutes and vehicle != "bike":
            ratio = SPEED["bike"] / SPEED[vehicle]
            travel_minutes = [dict(e, minutes=math.ceil(e["minutes"] * ratio), estimated=True)
                              if e["status"] == "OK" else e for e in travel_minutes]
        cached = any(p.get("cached") for p in selected)
        if travel_minutes is None:
            travel_minutes = self.maps.distance_matrix(
                start_lat=req["start_lat"],
                start_lng=req["start_lng"],
                places=selected,
                vehicle=vehicle, offline=cached, departure=req["departure_at"],
            )

        if places_from_maps:
            # Cong thoi gian gui xe vao chang den, khong sua du lieu ma tran trong cache.
            parking = {"walk":0,"car":7,"bike":4}[vehicle]
            travel_minutes = [dict(edge, minutes=edge["minutes"]+parking)
                              if edge["status"]=="OK" and edge["to"]!="START" else edge
                              for edge in travel_minutes]
        # Chi cho phep di tu chang truoc sang chang tiep theo.
        # Loi C++ van tinh lai thoi gian va chi phi tren cac canh hop le.
        order = req.get("visit_order")
        if places_from_maps and order and set(order) == set(req["required_interests"]):
            rank = {"START": -1}
            for place in selected:
                tag = place["tags"][0]
                if tag in order:
                    rank[place["id"]] = order.index(tag)
            ordered_edges = []
            for edge in travel_minutes:
                source, target = edge["from"], edge["to"]
                if source in rank and target in rank and rank[target] == rank[source] + 1:
                    ordered_edges.append(edge)
                else:
                    ordered_edges.append({"from": source, "to": target, "status": "NO_ROUTE"})
            travel_minutes = ordered_edges

        def compute(pool):
            ids = {p["id"] for p in pool} | {"START"}
            edges = [e for e in travel_minutes if e["from"] in ids and e["to"] in ids]
            result = run_plan({"request": planning_request, "places": pool, "travel_minutes": edges},
                              provider=str(data.get("provider") or "matrix"))
            return dict(result.body)

        by_id = {p["id"]: p for p in selected}
        road = {(e["from"], e["to"]):e for e in travel_minutes}
        def finish(route):
            route["request"] = req
            route["demo"] = data.get("sample") is True
            route.setdefault("warnings", [])
            if cached:
                route.setdefault("warnings", []).append("Goong đang giới hạn tra cứu. Có sử dụng địa điểm đã lưu.")
            if any(e.get("estimated") for e in travel_minutes):
                name = {"walk": "Đi bộ", "bike": "Xe máy", "car": "Ô tô"}[vehicle]
                note = f"{name} ước tính theo tốc độ {SPEED[vehicle]} km/h, chưa tính tình hình giao thông."
                route.setdefault("warnings", []).append(note)
            if route.get("status") != "OK":
                return
            if places_from_maps:
                previous_id = "START"
                sites = []
                for stop in route["stops"]:
                    sites.append(by_id[stop["id"]])
                    edge = road.get((previous_id,stop["id"]),{})
                    if "meters" in edge:
                        stop["road_meters"] = edge["meters"]
                    previous_id = stop["id"]
                if any(p.get("price") and p["price"]["source"]=="CATEGORY_ESTIMATE" for p in sites):
                    route["warnings"].append("Giá theo nhóm địa điểm là ước tính cho mỗi người.")
                if any(p.get("assumed_hours") for p in sites):
                    route["warnings"].append("Điểm thiếu giờ hoạt động dùng khung giả định 08:00–22:00.")
                if req.get("food_near_zoo"):
                    route["warnings"].append("Quán ăn được tìm trong phạm vi 2 km đường thẳng từ Thảo Cầm Viên.")
                if any(p.get("profile")=="zoo" for p in sites):
                    route["warnings"].append("Giá Thảo Cầm Viên là ước tính theo đầu người. Chưa tính mức giá riêng cho trẻ em.")
                if any(p.get("profile")=="cinema" for p in sites):
                    route["warnings"].append("Dự kiến 135 phút gồm mua vé và xem phim. Chưa xác nhận suất chiếu.")
                if any(p.get("profile") in ("park","promenade","shopping") for p in sites):
                    route["warnings"].append("Chi phí công viên, phố đi bộ hoặc mua sắm là khoản chi dự kiến, không phải giá vé.")
                if any(e.get("traffic") for e in travel_minutes):
                    route["warnings"].append("Thời gian ô tô dùng dữ liệu giao thông TomTom tại lúc khởi hành.")
                if parking:
                    route["warnings"].append(f"Mỗi chặng đã cộng {parking} phút gửi xe.")
                activities.estimate_extras(req,route)
            for stop in route["stops"]:
                if req.get("venue") and req.get("dish") and by_id[stop["id"]].get("specific"):
                    if not all(w in search_words(stop["name"]) for w in search_words(req["dish"])):
                        route.setdefault("warnings", []).append(f"Chưa xác nhận {stop['name']} có bán {req['dish']}.")
                stop["place_id"] = by_id[stop["id"]].get("place_id",stop["id"])
                stop["address"] = by_id[stop["id"]].get("address", "")
            if route.get("exhaustive"):
                pid = "plan_" + uuid.uuid4().hex[:12]
                route["plan_id"] = pid
                self.plans[(str(data.get("session_id") or "default"), pid)] = (route, req, by_id, travel_minutes)
            if places_from_maps and data.get("travel_minutes") is None:
                points = [(req["start_lat"], req["start_lng"])]
                points.extend((s["lat"], s["lng"]) for s in route["stops"])
                departure = req["departure_at"] if any(e.get("traffic") for e in travel_minutes) else None
                route.update(self.maps.route_lines(points, vehicle, departure))

        body = compute(selected)
        choices = [body]
        if (data.get("places") is None or data.get("sample") is True) and body.get("status") == "OK":
            # Dung lai ma tran. Moi lan doi mot diem, van kiem tra bang loi C++.
            excluded = set()
            for _ in range(3):
                stops = choices[-1]["stops"]
                movable = [s for s in stops if by_id[s["id"]] not in locked.values()]
                if not movable:
                    break
                change = next((s for s in movable if by_id[s["id"]].get("specific")), movable[0])
                excluded.add(change["id"])
                pool = [p for p in selected if p["id"] not in excluded]
                if not pool or (specific and not any(p.get("specific") for p in pool)):
                    break
                other = compute(pool)
                if other.get("status") != "OK":
                    break
                choices.append(other)
            if req["max_stops"] == 1:
                choices.sort(key=lambda r: r["stops"][0]["travel_minutes"])
        with ThreadPoolExecutor(max_workers=4) as executor:
            list(executor.map(finish, choices))
        body = choices[0]
        body["alternatives"] = choices[1:]
        status = body.get("status", "ERROR")
        if status == "OK" and places_from_maps:
            self.sessions[sid] = req
            self.last_routes[sid] = body
        if status == "FALLBACK" and places_from_maps:
            body["message"] = activities.reason_message(body)
        code = body.get("code", status) if status == "ERROR" else status
        return HTTP_CODE.get(code, 200 if status != "ERROR" else 500), body

    def retry_missing_places(self, payload, body, message):
        req = payload["request"]
        choices = {}
        for tag in body.get("missing_tags",[]):
            base = TAG_TO_QUERY.get(tag,tag)
            current = req.get("queries",{}).get(tag) or base
            if req.get("targets",{}).get(tag) or search_words(current) != search_words(base):
                continue
            if tag=="food" and (req.get("dish") or req.get("venue")):
                continue
            aliases = [query for query in CATEGORY_ALIASES.get(tag,[]) if query != base]
            if aliases:
                choices[tag] = aliases
        queries = self.llm.retry_queries(message,choices)
        if not queries:
            return None
        try:
            code, route = self.plan(payload,retry_queries=queries)
        except (TimeoutError, urllib.error.URLError, MapRateLimit):
            return None
        if route.get("status") == "OK":
            route.setdefault("warnings",[]).append("Haiku đã thử lại bằng từ khóa cùng nhóm địa điểm.")
            return code, route
        return None

    def chat(self, data: dict[str, Any]) -> tuple[int, dict[str, Any]]:
        msg = str(data.get("message") or data.get("text") or "").strip()
        if not msg:
            return 422, {"status": "ERROR", "code": "INVALID_INPUT", "message": "Thieu tin nhan"}
        st, parsed = self.parse(data)
        if st != 200:
            return st, parsed
        sid = str(data.get("session_id") or "default")
        if parsed.get("repeat"):
            pst, plan_body = 200, self.last_routes[sid]
        elif parsed.get("status") == "FALLBACK":
            pst, plan_body = 200, parsed
        else:
            payload = {"session_id":sid,"request":parsed["request"],"exclude_ids":data.get("exclude_ids")}
            pst, plan_body = self.plan(payload)
            if plan_body.get("reason") in ("WAIT_TOO_LONG", "MEAL_WINDOW_MISSED") and parsed["request"].get("meal_windows"):
                relaxed_req = dict(parsed["request"], meal_windows=[])
                r_st, r_body = self.plan({"session_id": sid, "request": relaxed_req, "exclude_ids": data.get("exclude_ids")})
                if r_body.get("status") == "OK":
                    r_body.setdefault("warnings", []).append("Đã nới khung giờ bữa ăn cố định để tránh phải chờ quá lâu.")
                    pst, plan_body = r_st, r_body
            if plan_body.get("reason") == "REQUIRED_MISSING":
                recovered = self.retry_missing_places(payload, plan_body, msg)
                if recovered:
                    pst, plan_body = recovered
        if plan_body.get("status") == "OK":
            names = " → ".join(s["name"] for s in plan_body["stops"])
            answer = f"Gợi ý đầu tiên: {names}. Tổng thời gian {plan_body['total_min']} phút."
            if parsed.get("repeat"):
                answer = "Lịch trình gần nhất: " + names + f". Tổng thời gian {plan_body['total_min']} phút."
            if not parsed.get("repeat") and not plan_body.get("demo"):
                weather = self.maps.rain_advice(parsed["request"],plan_body)
                if weather:
                    plan_body["warnings"].append(weather)
                    answer += " " + weather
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
        with manual.lock:
            result=self.draft(data)[1]
            if data.get("edits") or manual.exchange({"op":"session.state"}).get("can_undo"):
                return 200,result
            # Nhat ky H2 tuy chon. Loi ghi nhat ky khong huy draft.save.
            try:
                payload=build_save_payload(plan_ok, req)
                HISTORY_FILE.parent.mkdir(parents=True,exist_ok=True)
                result["journal"]=run_save(payload,str(HISTORY_FILE)).body.get("status")
            except (OSError,ValueError,RuntimeError):
                result["journal"]="SAVE_FAILED"
            return 200,result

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

_RATE_LOCK = threading.Lock()
_RATE_BUCKETS: dict[str, deque[float]] = {}
_RATE_PATHS = {"/api/v1/chat", "/api/v1/parse", "/api/v1/suggest"}


def _check_rate_limit(handler: BaseHTTPRequestHandler, path: str, data: dict[str, Any]) -> bool:
    """Gioi han luot goi API ngoai theo IP de chong spam khi mo web cong khai."""
    limited = path in _RATE_PATHS or (path == "/api/v1/plan" and not data.get("sample") and data.get("places") is None)
    if not limited:
        return True
    xff = (handler.headers.get("X-Forwarded-For") or "").split(",")[0].strip()
    ip = xff or (handler.client_address[0] if handler.client_address else "")
    if ip in ("127.0.0.1", "::1", "") and os.getenv("RATE_LIMIT_LOCAL", "0") != "1":
        return True
    limit = max(5, int(os.getenv("RATE_LIMIT_MAX", "25")))
    window = max(60, int(os.getenv("RATE_LIMIT_WINDOW", "600")))
    now = time.monotonic()
    with _RATE_LOCK:
        bucket = _RATE_BUCKETS.setdefault(ip, deque())
        while bucket and now - bucket[0] > window:
            bucket.popleft()
        if len(bucket) >= limit:
            return False
        bucket.append(now)
    return True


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

        if not _check_rate_limit(self, path, data):
            self._send_json(429, {"status": "ERROR", "code": "RATE_LIMITED",
                                  "message": "Bạn thao tác hơi nhanh. Vui lòng thử lại sau ít phút."})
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
                if not isinstance(points, list) or not 2 <= len(points) <= 21:
                    raise ValueError("Invalid number of points")
                waypoints = []
                for point in points:
                    lat, lng = float(point["lat"]), float(point["lng"])
                    if not (-90 <= lat <= 90 and -180 <= lng <= 180):
                        raise ValueError("Invalid coordinates")
                    waypoints.append((lat, lng))
                self._send_json(200, GATEWAY.maps.route_lines(waypoints, vehicle))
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
                    if result.get("provider") == "tomtom" and len(result.get("items") or []) >= 2:
                        result["items"] = GATEWAY.llm.rerank_places(text.strip(), result["items"], max_keep=5)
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
            elif path in ("/api/v1/places","/api/v1/suggest") and (os.getenv("SR_H2")=="OFF" or not Path(find_core_exe()).exists()):
                self._send_json(200,{"items":[]})
            elif path == "/api/v1/places":
                self._send_json(200, GATEWAY.browser.search(data))
            elif path == "/api/v1/bookmark":
                self._send_json(200, GATEWAY.browser.bookmark(data))
            elif path == "/api/v1/suggest":
                items = GATEWAY.maps.suggest(str(data.get("text", "")),
                    float(data.get("lat", 10.7769)),float(data.get("lng", 106.6955)))
                self._send_json(200, {"status":"OK", "items":items})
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
            code={"STALE":409,"NOT_FOUND":404,"LOST":503}.get(ex.code,HTTP_CODE.get(ex.code,422))
            self._send_json(code,{"status":"ERROR","code":ex.code,"message":str(ex)})
        except GeminiUnavailable as ex:
            log_request_failure(path, ex)
            self._send_json(503, {"status": "ERROR", "code": "GEMINI_UNAVAILABLE", "message": str(ex)})
        except MapRateLimit as ex:
            log_request_failure(path, ex)
            self._send_json(429, {"status": "ERROR", "code": "MAP_RATE_LIMIT", "message": "Goong đang giới hạn lượt tra cứu. Vui lòng thử lại sau ít phút."})
        except (TimeoutError, urllib.error.URLError) as ex:
            log_request_failure(path, ex)
            self._send_json(503, {"status":"ERROR","code":"MAP_UNAVAILABLE",
                                  "message":"Dịch vụ bản đồ chưa phản hồi. Hãy thử lại sau."})
        except (KeyError, ValueError, TypeError) as ex:
            log_request_failure(path, ex)
            self._send_json(422, {"status": "ERROR", "code": "INVALID_INPUT", "message": "Không xử lý được yêu cầu. Kiểm tra dữ liệu và kết nối."})
        except Exception as ex:
            log_request_failure(path, ex)
            self._send_json(500, {"status": "ERROR", "code": "INTERNAL", "message": "Không xử lý được yêu cầu. Kiểm tra dữ liệu và kết nối."})


def main() -> None:
    host = os.getenv("GATEWAY_HOST", "127.0.0.1")
    port = int(os.getenv("PORT") or os.getenv("GATEWAY_PORT", "8000"))
    server = ThreadingHTTPServer((host, port), RequestHandler)
    print(f"[SmartRoute N1] Dang chay tai http://{host}:{port} (Ctrl+C de dung)", flush=True)
    try:
        server.serve_forever()
    finally:
        manual.close()
        server.server_close()


if __name__ == "__main__":
    main()


