"""[N1] gateway/maps.py
Tich hop Goong Maps REST API V2 (https://docs.goong.io) tu bien moi truong GOONG_API_KEY
va GOONG_API_MAPTILES. Cung cap Geocode, Place Autocomplete, Place Detail, Distance Matrix V2
va du phong Haversine khi mat mang / che do ngoai tuyen.
"""

from __future__ import annotations

import json
import math
from datetime import datetime, date, timedelta, timezone
import subprocess
from pathlib import Path
from .cache import Cache
from . import activities
from .core import find_core_exe
from .schema import ROOT_N1
import re
import unicodedata
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import os
import urllib.error
import urllib.parse
import urllib.request
from typing import Any

from .schema import distance_m, load_env

class MapRateLimit(RuntimeError):
    pass


# Tốc độ giả định khi không có dữ liệu đường đi, tính bằng km/h.
SPEED = {"bike": 25, "walk": 5, "car": 30}

GOONG_BASE = "https://rsapi.goong.io"

# Pham vi TP. Ho Chi Minh (bao gom TP. Thu Duc va cac huyen ngoai thanh).
HCMC_CENTER = (10.7769, 106.7009)
HCMC_BOUNDS = (10.35, 106.35, 11.16, 107.03)  # south, west, north, east
_GENERIC_POI_NAMES = {
    "quan an", "nha hang", "com", "quan com", "ca phe", "quan ca phe",
    "tiem ca phe", "cafe", "tra sua", "quan tra sua", "quan nuoc", "quan nhau",
}


def in_hcmc(lat: float, lng: float) -> bool:
    s, w, n, e = HCMC_BOUNDS
    return s <= float(lat) <= n and w <= float(lng) <= e


def _strip_domains(text: str) -> str:
    return re.sub(r"\.(?:com|vn|net|org|io|edu|gov)\b", "", str(text or ""), flags=re.I)


def _with_hcmc(address: str) -> str:
    words = " ".join(search_words(address))
    if any(k in words for k in ("ho chi minh", "hcm", "tphcm", "sai gon", "saigon")):
        return address
    return f"{address}, Hồ Chí Minh"


HCMC_LANDMARKS = [
    (
        ("pho di bo nguyen hue", "duong nguyen hue", "nguyen hue walking street"),
        {
            "place_id": "hcmc:nguyen_hue",
            "name": "Phố đi bộ Nguyễn Huệ",
            "address": "Nguyễn Huệ, Bến Nghé, Quận 1, Hồ Chí Minh",
            "lat": 10.773995,
            "lng": 106.703675,
            "types": ["tourist_attraction", "point_of_interest"],
        },
    ),
    (
        ("dinh doc lap", "dinh thong nhat", "independence palace", "reunification palace"),
        {
            "place_id": "hcmc:dinh_doc_lap",
            "name": "Dinh Độc Lập",
            "address": "135 Nam Kỳ Khởi Nghĩa, Bến Thành, Quận 1, Hồ Chí Minh",
            "lat": 10.777209,
            "lng": 106.695627,
            "types": ["tourist_attraction", "museum"],
        },
    ),
    (
        ("bao tang chung tich chien tranh", "war remnants museum"),
        {
            "place_id": "hcmc:war_remnants",
            "name": "Bảo tàng Chứng tích Chiến tranh",
            "address": "28 Võ Văn Tần, Phường 6, Quận 3, Hồ Chí Minh",
            "lat": 10.779373,
            "lng": 106.69219,
            "types": ["museum", "tourist_attraction"],
        },
    ),
    (
        ("nha tho duc ba", "notre dame cathedral"),
        {
            "place_id": "hcmc:nha_tho_duc_ba",
            "name": "Nhà thờ Đức Bà Sài Gòn",
            "address": "01 Công xã Paris, Bến Nghé, Quận 1, Hồ Chí Minh",
            "lat": 10.779784,
            "lng": 106.699019,
            "types": ["tourist_attraction", "church"],
        },
    ),
    (
        ("buu dien thanh pho", "buu dien trung tam", "buu dien sai gon", "saigon central post office"),
        {
            "place_id": "hcmc:buu_dien_tp",
            "name": "Bưu điện Trung tâm Sài Gòn",
            "address": "02 Công xã Paris, Bến Nghé, Quận 1, Hồ Chí Minh",
            "lat": 10.779843,
            "lng": 106.699862,
            "types": ["tourist_attraction", "post_office"],
        },
    ),
    (
        ("cho ben thanh", "ben thanh market"),
        {
            "place_id": "hcmc:cho_ben_thanh",
            "name": "Chợ Bến Thành",
            "address": "Lê Lợi, Bến Thành, Quận 1, Hồ Chí Minh",
            "lat": 10.772536,
            "lng": 106.697982,
            "types": ["tourist_attraction", "shopping_mall"],
        },
    ),
    (
        ("thao cam vien", "saigon zoo"),
        {
            "place_id": "hcmc:thao_cam_vien",
            "name": "Thảo Cầm Viên Sài Gòn",
            "address": "2 Nguyễn Bỉnh Khiêm, Bến Nghé, Quận 1, Hồ Chí Minh",
            "lat": 10.78732,
            "lng": 106.70505,
            "types": ["zoo", "park", "tourist_attraction"],
        },
    ),
    (
        ("ho con rua", "turtle lake"),
        {
            "place_id": "hcmc:ho_con_rua",
            "name": "Hồ Con Rùa",
            "address": "Công trường Quốc tế, Quận 3, Hồ Chí Minh",
            "lat": 10.7827,
            "lng": 106.6959,
            "types": ["tourist_attraction"],
        },
    ),
    (
        ("ben bach dang", "cong vien ben bach dang"),
        {
            "place_id": "hcmc:ben_bach_dang",
            "name": "Công viên Bến Bạch Đằng",
            "address": "Tôn Đức Thắng, Bến Nghé, Quận 1, Hồ Chí Minh",
            "lat": 10.77355,
            "lng": 106.70698,
            "types": ["park", "tourist_attraction"],
        },
    ),
    (
        ("landmark 81",),
        {
            "place_id": "hcmc:landmark_81",
            "name": "Landmark 81",
            "address": "720A Điện Biên Phủ, Bình Thạnh, Hồ Chí Minh",
            "lat": 10.79497,
            "lng": 106.72185,
            "types": ["tourist_attraction", "shopping_mall"],
        },
    ),
    (
        ("pho di bo bui vien", "bui vien"),
        {
            "place_id": "hcmc:bui_vien",
            "name": "Phố đi bộ Bùi Viện",
            "address": "Bùi Viện, Phạm Ngũ Lão, Quận 1, Hồ Chí Minh",
            "lat": 10.76742,
            "lng": 106.69374,
            "types": ["tourist_attraction"],
        },
    ),
    (
        ("ga quoc noi san bay tan son nhat", "nha ga quoc noi tan son nhat", "ga quoc noi tan son nhat"),
        {
            "place_id": "hcmc:tsn_domestic",
            "name": "Ga Quốc Nội Sân Bay Tân Sơn Nhất",
            "address": "Trường Sơn, Phường 2, Tân Bình, Hồ Chí Minh",
            "lat": 10.81340,
            "lng": 106.66340,
            "types": ["airport", "airport_terminal"],
        },
    ),
    (
        ("ga quoc te san bay tan son nhat", "nha ga quoc te tan son nhat", "san bay tan son nhat"),
        {
            "place_id": "hcmc:tsn_international",
            "name": "Ga Quốc Tế Sân Bay Tân Sơn Nhất",
            "address": "Trường Sơn, Phường 2, Tân Bình, Hồ Chí Minh",
            "lat": 10.81650,
            "lng": 106.66450,
            "types": ["airport", "airport_terminal"],
        },
    ),
]


def resolve_hcmc_landmark(text: str) -> dict[str, Any] | None:
    norm = " ".join(search_words(text))
    if not norm:
        return None
    for keys, info in HCMC_LANDMARKS:
        if any(k in norm for k in keys):
            return dict(info)
    return None

TAG_TO_QUERY = {
    "food": "quán ăn",
    "cafe": "quán cà phê",
    "history": "bảo tàng",
    "culture": "nhà hát",
    "nature": "công viên",
    "shopping": "trung tâm thương mại",
    "entertainment": "khu vui chơi",
    "checkin": "phố đi bộ",
}

# Ma danh muc POI chinh thuc cua TomTom de tranh tra nham truong hoc/cua hang/ten mien.
TOMTOM_CATEGORY_SET = {
    "food": "7315",          # Restaurant
    "cafe": "9376",          # Cafe / Pub
    "cinema": "7342",        # Movie Theater
    "nature": "9362",        # Park & Recreation Area
    "history": "7317",       # Museum
    "shopping": "7373",      # Shopping Center
}

TAG_DEFAULT_PRICE = {
    "food": (50000, 70000, 100000),
    "cafe": (35000, 45000, 65000),
    "history": (30000, 40000, 50000),
    "culture": (40000, 50000, 80000),
    "nature": (0, 0, 0),
    "shopping": (50000, 100000, 200000),
    "entertainment": (80000, 120000, 180000),
    "checkin": (0, 0, 0),
}

TAG_DEFAULT_VISIT = {
    "food": 50,
    "cafe": 40,
    "history": 60,
    "culture": 60,
    "nature": 45,
    "shopping": 60,
    "entertainment": 75,
    "checkin": 35,
}


def search_words(text):
    plain = unicodedata.normalize("NFD", text.lower().replace("đ", "d"))
    plain = "".join(c for c in plain if not unicodedata.combining(c))
    return re.findall(r"[a-z0-9]+", plain)


def matches_place_name(value, wanted):
    # Phở và Phố trùng nhau khi bỏ dấu, nhưng chỉ Phở là tên món.
    if wanted.strip().casefold() == "phở":
        words = re.findall(r"[^\W\d_]+",unicodedata.normalize("NFC",value.casefold()))
        return "phở" in words or "pho" in words
    return set(search_words(wanted)).issubset(search_words(value))


def matches_area(address, area):
    if set(search_words(area)).issubset(search_words(address)):
        return True
    if search_words(area) in (["phu","nhuan"],["quan","phu","nhuan"]):
        wards = {"duc nhuan","cau kieu","phu nhuan"}
        parts = address.split(",")
        if len(parts) >= 2 and search_words(parts[-1]) == ["ho","chi","minh"]:
            return " ".join(search_words(parts[-2])).removeprefix("phuong ") in wards
    return False


def matches_district(address, district):
    # So khop tung phan dia chi de khong nham Quan 1 voi Quan 10, 11, 12.
    parts = [" ".join(search_words(part)) for part in address.split(",")]
    target = " ".join(search_words(district))
    for part in parts:
        if re.fullmatch(r"quan [0-9]+", part):
            return part == target
    # Goong co the chi ghi phuong va thanh pho trong dia chi moi.
    if target != "quan 1" or len(parts) < 2 or "ho chi minh" not in parts[-1]:
        return False
    ward = parts[-2].removeprefix("phuong ")
    return ward in {"ben thanh", "sai gon", "tan dinh", "cau ong lanh"}


def tomtom_windows(hours, day):
    """Chi dung khoang gio dung ngay dia phuong, cat ca qua dem tai 0h."""
    if not isinstance(hours, dict):
        return []
    windows = []
    for period in hours.get("timeRanges") or []:
        try:
            times = []
            for key in ("startTime", "endTime"):
                value = period[key]
                offset = (date.fromisoformat(value["date"]) - day).days
                hour, minute = value["hour"], value["minute"]
                if type(hour) != int or type(minute) != int or not (0 <= hour < 24 and 0 <= minute < 60):
                    return []
                times.append(offset * 1440 + hour * 60 + minute)
        except (TypeError, KeyError, ValueError):
            return []
        start, end = max(0, times[0]), min(1440, times[1])
        if start < end:
            windows.append([start, end])
    merged = []
    for start, end in sorted(windows):
        if merged and start <= merged[-1][1]:
            merged[-1][1] = max(end, merged[-1][1])
        else:
            merged.append([start, end])
    return merged


def official_visit(point, day):
    # Doi chieu ca ten va vi tri de tranh nham diem cung ten o tinh khac.
    name = " ".join(search_words(point["label"].split(",")[0]))
    lat, lng = point["lat"], point["lng"]
    if name in ("pho di bo nguyen hue", "duong nguyen hue", "nguyen hue walking street"):
        if distance_m(lat, lng, 10.773995, 106.703675) <= 500:
            return dict(windows=[[0, 1440]], price=0,
                        source="https://hello.hochiminhcity.gov.vn/vi/discover/pho-di-bo-nguyen-hue",
                        note="Không gian công cộng mở cả ngày. 00:00 ở ô đóng cửa là cuối ngày. Miễn phí tham quan.")
    if name in ("dinh doc lap", "dinh thong nhat", "di tich dinh doc lap",
                "dinh thong nhat dinh doc lap", "independence palace", "reunification palace"):
        if distance_m(lat, lng, 10.777209, 106.695627) <= 300:
            return dict(windows=[[420, 1080]], price=40000 if day >= date(2025,8,1) else None,
                        source="https://dinhdoclap.gov.vn/gio-tham-quan/",
                        note="Vé người lớn chỉ tham quan Dinh. Vé gồm Nhà trưng bày là 80.000đ.")
    if name in ("bao tang chung tich chien tranh", "war remnants museum",
                "bao tang chung tich chien tranh war remnants museum"):
        if distance_m(lat, lng, 10.779373, 106.69219) <= 200:
            return dict(windows=[[450, 1050]], price=60000 if day >= date(2026,10,1) else None,
                        source="https://ticket.baotangchungtichchientranh.vn/terms-and-conditions.html",
                        note="Vé phổ thông. Ngừng nhận khách lúc 17:00. Sinh viên đăng ký trước có thể được miễn vé.")
    return None


class MapsClient:
    """Lop goi Goong Maps API V2 (ho tro ca online va du phong offline)."""

    def __init__(self, api_key: str | None = None, timeout: float = 12.0):
        load_env()
        self.api_key = api_key if api_key is not None else os.getenv("GOONG_API_KEY", "")
        self.maptiles_key = os.getenv("GOONG_API_MAPTILES", "")
        self.timeout = timeout
        self.offers = {}
        catalog = ROOT_N1 / "core/data/h2_prices.json"
        if catalog.is_file():
            try:
                offers = json.loads(catalog.read_text(encoding="utf-8-sig"))
            except (ValueError,OSError):
                offers = {}
            if not isinstance(offers,dict):
                offers = {}
            for pid, offer in offers.items():
                if not isinstance(offer,dict):
                    continue
                prices = [offer.get(k) for k in ("min","expected","max")]
                if not all(type(v) is int and v >= 0 for v in prices) or prices != sorted(prices):
                    continue
                if offer.get("source") == "VERIFIED" and offer.get("checked_on"):
                    try:
                        age = (date.today() - date.fromisoformat(offer["checked_on"])).days
                    except (TypeError,ValueError):
                        continue
                    if 0 <= age <= 90:
                        self.offers[pid] = offer
        self.cache = Cache(os.getenv("SR_CACHE", str(ROOT_N1 / "core/data/cache.sqlite3")))

    def _get_json(self, path: str, params: dict[str, Any]) -> dict[str, Any]:
        key = path + ":" + sha256(json.dumps(params,sort_keys=True).encode()).hexdigest()
        cached = self.cache.get(key)
        if cached is not None:
            return cached
        if not self.api_key:
            raise RuntimeError("Thieu GOONG_API_KEY trong file .env")
        q = dict(params)
        q["api_key"] = self.api_key
        url = f"{GOONG_BASE}{path}?{urllib.parse.urlencode(q)}"
        req = urllib.request.Request(
            url,
            headers={"Accept": "application/json", "User-Agent": "Mozilla/5.0"},
        )
        try:
            with urllib.request.urlopen(req, timeout=self.timeout) as resp:
                result = json.loads(resp.read().decode("utf-8"))
        except urllib.error.HTTPError as exc:
            if exc.code == 429:
                raise MapRateLimit("Goong đã giới hạn lượt tra cứu. Hãy thử lại sau hoặc xem lộ trình mẫu.") from exc
            raise
        if isinstance(result, dict) and result.get("status", "OK") == "OK" and not result.get("error"):
            ttl = 86400 if path == "/v2/direction" else (900 if path == "/v2/distancematrix" else 1209600)
            self.cache.put(key, result, ttl)
        return result

    def geocode(self, address: str) -> dict[str, Any] | None:
        """Forward Geocode trong pham vi TP.HCM (Goong + du phong TomTom)."""
        query = _with_hcmc(str(address or "").strip())
        if not query:
            return None
        try:
            data = self._get_json("/v2/geocode", {"address": query})
            for item in data.get("results") or []:
                loc = item.get("geometry", {}).get("location", {})
                if "lat" not in loc or "lng" not in loc:
                    continue
                lat, lng = float(loc["lat"]), float(loc["lng"])
                if not in_hcmc(lat, lng):
                    continue
                return {
                    "place_id": item.get("place_id", ""),
                    "label": item.get("formatted_address") or item.get("name") or address,
                    "lat": lat,
                    "lng": lng,
                }
        except (MapRateLimit, OSError, RuntimeError, ValueError):
            pass
        landmark = resolve_hcmc_landmark(address)
        if landmark:
            return {
                "place_id": landmark["place_id"],
                "label": f"{landmark['name']}, {landmark['address']}",
                "lat": landmark["lat"],
                "lng": landmark["lng"],
            }
        fallback = self.tomtom_places(query, HCMC_CENTER[0], HCMC_CENTER[1], radius_km=40.0, limit=3)
        if not fallback and query != address:
            fallback = self.tomtom_places(address, HCMC_CENTER[0], HCMC_CENTER[1], radius_km=40.0, limit=3)
        if fallback:
            first = fallback[0]
            return {
                "place_id": first["place_id"],
                "label": first.get("address") or first.get("name") or address,
                "lat": first["lat"],
                "lng": first["lng"],
            }
        return None

    def _tomtom_types(self, poi: dict[str, Any]) -> list[str]:
        cats = " ".join(str(c).lower() for c in (poi.get("categories") or []))
        types = []
        mapping = [
            (("restaurant", "dining", "noodle", "vietnamese", "fast food", "eatery", "nhà hàng", "quán ăn", "food"), "restaurant"),
            (("cafe", "coffee", "tea", "cà phê", "trà"), "cafe"),
            (("bakery", "bánh"), "bakery"),
            (("park", "garden", "công viên", "vườn"), "park"),
            (("zoo", "thảo cầm viên", "sở thú"), "zoo"),
            (("museum", "bảo tàng"), "museum"),
            (("cinema", "movie", "rạp", "theater"), "movie_theater"),
            (("shopping", "mall", "market", "trung tâm thương mại", "chợ", "siêu thị"), "shopping_mall"),
            (("airport", "sân bay", "terminal"), "airport"),
            (("tourist", "attraction", "landmark", "monument", "palace", "church", "temple", "pagoda", "di tích"), "tourist_attraction"),
        ]
        for keywords, gtype in mapping:
            if any(k in cats for k in keywords):
                types.append(gtype)
        return types

    def tomtom_places(
        self,
        text: str,
        lat: float | None = None,
        lng: float | None = None,
        radius_km: float = 15.0,
        limit: int = 8,
        category_set: str = "",
    ) -> list[dict[str, Any]]:
        """Tim dia diem trong TP.HCM qua TomTom Search API (du phong cho Goong o H2)."""
        key = os.getenv("TOMTOM_API_KEY", "").strip()
        text = str(text or "").strip()
        if not key or not text:
            return []
        s, w, n, e = HCMC_BOUNDS
        params: dict[str, Any] = {
            "countrySet": "VN",
            "limit": max(1, min(20, int(limit) + 6)),
            "language": "vi-VN",
            "openingHours": "nextSevenDays",
            "topLeft": f"{n},{w}",
            "btmRight": f"{s},{e}",
        }
        if category_set:
            params["categorySet"] = category_set
        if lat is not None and lng is not None and in_hcmc(lat, lng):
            params["lat"] = f"{float(lat):.5f}"
            params["lon"] = f"{float(lng):.5f}"
            params["radius"] = max(1000, min(40000, int(round(radius_km * 1000))))
        else:
            params["lat"] = f"{HCMC_CENTER[0]:.5f}"
            params["lon"] = f"{HCMC_CENTER[1]:.5f}"
            params["radius"] = 40000
        encoded = urllib.parse.quote(text, safe="")
        cache_key = "tomtom-places-hcmc:" + sha256((encoded + json.dumps(params, sort_keys=True)).encode()).hexdigest()
        rows = self.cache.get(cache_key)
        if rows is None:
            url = f"https://api.tomtom.com/search/2/search/{encoded}.json?{urllib.parse.urlencode(dict(params, key=key))}"
            try:
                with urllib.request.urlopen(url, timeout=self.timeout) as response:
                    rows = json.load(response).get("results") or []
            except (OSError, ValueError, KeyError, TypeError):
                return []
            if isinstance(rows, list) and rows:
                self.cache.put(cache_key, rows, 21600)
        items: list[dict[str, Any]] = []
        generic_items: list[dict[str, Any]] = []
        q_norm = unicodedata.normalize("NFC", text.casefold())
        for row in rows if isinstance(rows, list) else []:
            pos = row.get("position") or {}
            rlat, rlng = pos.get("lat"), pos.get("lon")
            if type(rlat) not in (int, float) or type(rlng) not in (int, float):
                continue
            if not in_hcmc(rlat, rlng):
                continue
            poi = row.get("poi") or {}
            addr_obj = row.get("address") or {}
            address = addr_obj.get("freeformAddress") or ""
            sub = addr_obj.get("countrySecondarySubdivision") or addr_obj.get("municipalitySubdivision") or ""
            if sub and sub.lower() not in address.lower():
                address = f"{address}, {sub}" if address else sub
            name = poi.get("name") or address
            if not name:
                continue
            # Tranh khop nham ten mien .com/.vn hoac nham dau pho/pho, hue/hue
            name_nfc = unicodedata.normalize("NFC", name.casefold())
            if "cơm" in q_norm and ".com" in name.lower() and "cơm" not in name_nfc:
                continue
            if "phở" in q_norm and "phố" in name_nfc and "phở" not in name_nfc:
                continue
            if "phố" in q_norm and "phở" in name_nfc and "phố" not in name_nfc:
                continue
            if "huệ" in q_norm and "huế" in name_nfc and "huệ" not in name_nfc:
                continue
            raw_id = str(row.get("id") or sha256(f"{name}:{rlat}:{rlng}".encode()).hexdigest()[:16])
            pid = "tomtom:" + raw_id
            detail = {
                "place_id": pid,
                "types": self._tomtom_types(poi),
                "opening_hours": None,
                "tomtom_hours": poi.get("openingHours"),
                "rating": None,
                "address": address,
                "name": name,
                "lat": float(rlat),
                "lng": float(rlng),
                "provider": "tomtom",
            }
            self.cache.put("place:" + pid, detail, 1209600)
            if " ".join(search_words(name)) in _GENERIC_POI_NAMES:
                generic_items.append(detail)
            else:
                items.append(detail)
        return (items + generic_items)[:max(1, int(limit))]

    def tomtom_reverse_geocode(self, lat: float, lng: float) -> dict[str, Any] | None:
        """Tra dia chi tu toa do qua TomTom (du phong cho Goong reverse geocode)."""
        key = os.getenv("TOMTOM_API_KEY", "").strip()
        if not key:
            return None
        cache_key = f"tomtom-rev:{lat:.5f},{lng:.5f}"
        cached = self.cache.get(cache_key)
        if cached is not None:
            return cached
        url = (
            f"https://api.tomtom.com/search/2/reverseGeocode/{lat:.6f},{lng:.6f}.json?"
            + urllib.parse.urlencode({"key": key, "language": "vi-VN"})
        )
        try:
            with urllib.request.urlopen(url, timeout=self.timeout) as response:
                rows = json.load(response).get("addresses") or []
            if not rows:
                return None
            addr = rows[0].get("address") or {}
            freeform = addr.get("freeformAddress") or ""
            if not freeform:
                return None
            result = {"address": freeform}
            self.cache.put(cache_key, result, 1209600)
            return result
        except (OSError, ValueError, KeyError, TypeError):
            return None

    def tomtom_search(self, text, bias=None):
        """Tim ten va dia chi trong TP.HCM de nguoi dung chon toa do."""
        key = os.getenv("TOMTOM_API_KEY", "").strip()
        if not key:
            return None
        query_words = search_words(_strip_domains(text))
        if not query_words:
            return []
        s, w, n, e = HCMC_BOUNDS
        params = {
            "countrySet": "VN",
            "limit": 12,
            "language": "vi-VN",
            "openingHours": "nextSevenDays",
            "topLeft": f"{n},{w}",
            "btmRight": f"{s},{e}",
        }
        if bias and in_hcmc(bias[0], bias[1]):
            lat, lng = bias
            params["lat"] = f"{lat:.5f}"
            params["lon"] = f"{lng:.5f}"
            params["radius"] = 25000
        else:
            params["lat"] = f"{HCMC_CENTER[0]:.5f}"
            params["lon"] = f"{HCMC_CENTER[1]:.5f}"
            params["radius"] = 40000
        encoded_text = urllib.parse.quote(text, safe="")
        cache_key = "tomtom-search-hcmc:" + sha256((encoded_text + str(params)).encode()).hexdigest()
        cached = self.cache.get(cache_key)
        if cached is not None:
            return cached
        query = urllib.parse.urlencode(dict(params, key=key))
        url = f"https://api.tomtom.com/search/2/search/{encoded_text}.json?{query}"
        try:
            with urllib.request.urlopen(url, timeout=self.timeout) as response:
                rows = json.load(response)["results"]
            if not isinstance(rows, list):
                return None
            items = []
            q_norm = unicodedata.normalize("NFC", str(text).casefold())
            for row in rows:
                position = row.get("position") or {}
                lat, lng = position.get("lat"), position.get("lon")
                if type(lat) not in (int, float) or type(lng) not in (int, float):
                    continue
                if not in_hcmc(lat, lng):
                    continue
                address = (row.get("address") or {}).get("freeformAddress") or ""
                name = (row.get("poi") or {}).get("name") or address
                if not name:
                    continue
                if "cơm" in q_norm and ".com" in name.lower() and "cơm" not in unicodedata.normalize("NFC", name.casefold()):
                    continue
                name_words = search_words(_strip_domains(name))
                if query_words[:3] == ["pho", "di", "bo"]:
                    # Loai ten quan an trung cum tu va chi chap nhan dung ten duong.
                    is_promenade = name_words[:len(query_words)] == query_words
                    street_name = search_words(address.split(",")[0])
                    is_named_street = (
                        len(query_words) > 3 and row.get("type") == "Street"
                        and street_name == ["duong"] + query_words[3:]
                    )
                    if not (is_promenade or is_named_street):
                        continue
                elif not set(query_words).issubset(name_words + search_words(_strip_domains(address))):
                    continue
                items.append({"place_id": row.get("id", ""), "label": name,
                              "address": address, "lat": lat, "lng": lng})
                hours = (row.get("poi") or {}).get("openingHours")
                if hours:
                    items[-1]["tomtom_hours"] = hours
                if len(items) == 5:
                    break
        except (OSError, ValueError, KeyError, TypeError, AttributeError):
            return None
        if items:
            self.cache.put(cache_key, items, 21600)
        return items

    def visit_info(self, point, day, provider):
        official = official_visit(point, day)
        if official:
            return official
        info = {}
        offer = self.offers.get(point.get("place_id"))
        if offer and provider == "goong":
            info.update(price=offer["expected"], note="Giá đã đối chiếu ngày " + offer["checked_on"])
        hours = point.get("tomtom_hours")
        if provider == "goong":
            # Chi dung gio tu TomTom neu cung ten va cach diem Goong toi da 80 m.
            label = point["label"].split(",")[0]
            nearby = self.tomtom_search(label, (point["lat"], point["lng"]))
            for item in nearby or []:
                if search_words(item["label"]) != search_words(label):
                    continue
                if distance_m(point["lat"], point["lng"], item["lat"], item["lng"]) <= 80:
                    hours = item.get("tomtom_hours")
                    break
        windows = tomtom_windows(hours, day)
        if windows:
            info.update(windows=windows, source="TomTom")
        return info

    def autocomplete(
        self,
        keyword: str,
        lat: float,
        lng: float,
        radius_km: float = 4.0,
        limit: int = 8,
    ) -> list[dict[str, Any]]:
        """Goi y dia diem quanh toa do (GET /v2/place/autocomplete)."""
        data = self._get_json(
            "/v2/place/autocomplete",
            {
                "input": keyword,
                "location": f"{lat},{lng}",
                "radius": max(1, int(round(radius_km))),
                "limit": limit,
            },
        )
        return data.get("predictions") or []

    def place_detail(self, place_id: str) -> dict[str, Any] | None:
        """Lay chi tiet toa do va ten dia diem (GET /v2/place/detail)."""
        cached = self.cache.get("place:" + place_id)
        if cached:
            return cached
        if str(place_id).startswith("hcmc:"):
            for _, info in HCMC_LANDMARKS:
                if info["place_id"] == place_id:
                    return dict(info, opening_hours=None, rating=None)
            return None
        if str(place_id).startswith("tomtom:"):
            return None
        data = self._get_json("/v2/place/detail", {"place_id": place_id})
        res = data.get("result")
        if not isinstance(res, dict):
            return None
        loc = res.get("geometry", {}).get("location", {})
        if "lat" not in loc or "lng" not in loc:
            return None
        detail = {
            "place_id": res.get("place_id", place_id),
            "types": res.get("types") or [],
            "opening_hours": res.get("opening_hours"),
            "rating": res.get("rating"),
            "address": res.get("formatted_address", ""),
            "name": res.get("name") or res.get("formatted_address") or "Địa điểm",
            "lat": float(loc["lat"]),
            "lng": float(loc["lng"]),
        }

        self.cache.put("place:" + place_id, detail, 1209600)
        return detail

    def suggest(self, text, lat, lng):
        text = text.strip()
        if not 3 <= len(text) <= 120 or not (-90 <= lat <= 90 and -180 <= lng <= 180):
            return []
        if not in_hcmc(lat, lng):
            lat, lng = HCMC_CENTER
        hits = [h for h in self.cache.suggest(text) if in_hcmc(h.get("lat", 0), h.get("lng", 0))]
        if hits:
            return hits
        if self.api_key:
            try:
                predictions = self.autocomplete(text, lat, lng, limit=4)
                def fetch(pid):
                    try:
                        return self.place_detail(pid)
                    except (OSError, ValueError, MapRateLimit):
                        return None
                ids = list(dict.fromkeys(p["place_id"] for p in predictions if p.get("place_id")))[:3]
                with ThreadPoolExecutor(max_workers=3) as pool:
                    items = [item for item in pool.map(fetch, ids) if item and in_hcmc(item["lat"], item["lng"])]
                if items:
                    return [h for h in self.cache.suggest(text) if in_hcmc(h.get("lat", 0), h.get("lng", 0))] or items
            except (MapRateLimit, OSError, RuntimeError, ValueError):
                pass
        return self.tomtom_places(text, lat, lng, radius_km=15.0, limit=5)

    def search_candidates(
        self,
        center_lat: float,
        center_lng: float,
        tags: list[str],
        radius_km: float = 15.0,
        limit: int = 12,
        dish: str = "", venue: str = "", area: str = "", cinema_area: str = "",
        queries=None, areas=None, targets=None, departure=None, excluded=(), locked=None, origin=None, locality="", food_near_zoo=False,
    ) -> list[dict[str, Any]]:
        """Tim ung vien quanh tam va dong goi du lieu chuan (kem nguon gia va khoang gia)."""
        search_tags = tags if tags else ["food", "cafe", "checkin"]
        locked = locked or {}
        queries = queries or {}
        areas = areas or {}
        targets = targets or {}
        seen = {place["place_id"] for place in locked.values()}
        places: list[dict[str, Any]] = []
        per_tag = max(3, limit // max(1, len(search_tags)) + 1)

        def get_detail(pid):
            try:
                return self.place_detail(pid)
            except MapRateLimit:
                return "RATE_LIMIT"
            except (OSError, ValueError):
                return None

        for tag in search_tags:
            if tag in locked:
                places.append(locked[tag])
                continue
            lat, lng = center_lat, center_lng
            destination = areas.get(tag,"")
            if destination:
                geo = self.geocode(destination + ", Hồ Chí Minh")
                if not geo:
                    continue
                lat, lng = geo["lat"], geo["lng"]
            specific = (dish or venue) and tag == ("food" if "food" in search_tags else search_tags[0])
            keyword = queries.get(tag) or TAG_TO_QUERY.get(tag, tag)
            zoo_food = food_near_zoo and tag=="food" and not targets.get(tag) and not specific
            if zoo_food:
                zoo = self.geocode("Thảo Cầm Viên, Hồ Chí Minh")
                if not zoo:
                    continue
                lat,lng = zoo["lat"],zoo["lng"]
                keyword = "quán ăn Nguyễn Bỉnh Khiêm"
            milk_tea = tag=="cafe" and search_words(keyword)==["tra","sua"]
            if milk_tea:
                keyword = "trà sữa"
            if search_words(keyword) == search_words(TAG_TO_QUERY.get(tag,tag)):
                keyword = TAG_TO_QUERY.get(tag,tag)
            if specific:
                keyword = " ".join(filter(None, [dish, venue, area or destination]))
            kind = activities.profile(tag, search_words(keyword))
            cinema = tag == "entertainment" and (cinema_area or kind == "cinema")
            if cinema:
                kind = "cinema"
                keyword = "rạp chiếu phim " + (cinema_area or destination)
                specific = False
            elif destination and not specific and not zoo_food:
                keyword += " " + destination
            elif not specific and not zoo_food and tag in ("cafe","food","nature") and (cinema_area or locality):
                keyword += " " + (cinema_area or locality)
            target = targets.get(tag,"")
            if target:
                keyword = target
            elif kind == "promenade" and " ".join(search_words(keyword)).startswith("pho di bo"):
                keyword = "phố đi bộ " + destination
            airport_pickup = target == "Ga Quốc Nội Sân Bay Tân Sơn Nhất"
            cached = False
            try:
                if target:
                    match = resolve_hcmc_landmark(target) or self.geocode(target + ", Hồ Chí Minh")
                    preds = []
                    if match and match.get("place_id"):
                        preds.append(dict(place_id=match["place_id"], description=match.get("label") or match.get("name", target)))
                else:
                    preds = self.autocomplete(keyword, lat, lng, radius_km=radius_km, limit=per_tag)
            except (MapRateLimit, OSError, RuntimeError):
                # Du phong TomTom Search: dung tu khoa sach + toa do tam + categorySet de loc dung loai POI.
                cat_set = ""
                if target:
                    tomtom_query = target
                elif cinema:
                    tomtom_query = "rạp chiếu phim"
                    cat_set = TOMTOM_CATEGORY_SET["cinema"]
                elif specific:
                    tomtom_query = " ".join(filter(None, [dish, venue]))
                    cat_set = TOMTOM_CATEGORY_SET.get(tag, "")
                else:
                    tomtom_query = queries.get(tag) or TAG_TO_QUERY.get(tag, tag)
                    cat_set = TOMTOM_CATEGORY_SET.get(tag, "")
                tt_radius = min(radius_km, 8.0) if (destination or cinema_area) and not target else radius_km
                tt_items = self.tomtom_places(tomtom_query, lat, lng, radius_km=tt_radius, limit=max(8, per_tag), category_set=cat_set)
                if not tt_items and cat_set:
                    tt_items = self.tomtom_places(tomtom_query, lat, lng, radius_km=tt_radius, limit=max(8, per_tag))
                if tt_items:
                    preds = [
                        dict(place_id=p["place_id"], description=p["name"], types=p.get("types") or [])
                        for p in tt_items
                    ]
                else:
                    hits = self.cache.suggest((venue or dish) if specific else keyword)
                    if not hits:
                        raise
                    preds = [dict(place_id=p["place_id"], description=p["name"]) for p in hits]
                    cached = True
            count_before = len(places)
            if specific:
                # Loai ket qua chi trung ten duong, khong trung ten quan/mon.
                needed = venue or dish
                preds = [p for p in preds if matches_place_name(p.get("description","").split(",")[0],needed)]
            # Goong doi khi tra ten duong hoac khu dan cu trung voi ten quan.
            allowed_types = {"food":{"restaurant","meal_delivery","meal_takeaway","bakery"},
                             "cafe":{"cafe","bakery"}, "nature":{"park","tourist_attraction"}}
            invalid = {"route","political","neighborhood","bus_station","transit_station"}
            if tag in allowed_types:
                valid = []
                for item in preds:
                    types = set(item.get("types") or [])
                    if types & invalid:
                        continue
                    if not target and not specific and types and not types.intersection(allowed_types[tag]):
                        continue
                    valid.append(item)
                preds = valid
            ids = list(dict.fromkeys(p["place_id"] for p in preds if p.get("place_id")))
            ids = [pid for pid in ids if pid not in seen][:min(4,per_tag)]
            with ThreadPoolExecutor(max_workers=2) as pool:
                details = list(pool.map(get_detail, ids))
            for pid, detail in zip(ids, details):
                if not detail or detail=="RATE_LIMIT":
                    continue
                name = search_words(detail["name"])
                if tag in allowed_types and set(detail.get("types",[])) & invalid:
                    continue
                if not detail.get("types") and not target and not specific:
                    if tag in ("food","cafe") and name==search_words(TAG_TO_QUERY[tag]):
                        continue
                if milk_tea and "tra sua" not in " ".join(name) and "milk tea" not in " ".join(name):
                    continue
                if zoo_food:
                    types = set(detail.get("types",[]))
                    if types and "meal_delivery" in types and "restaurant" not in types:
                        continue
                    if distance_m(lat,lng,detail["lat"],detail["lng"]) > 2000:
                        continue
                if target and not set(search_words(target)).issubset(name):
                    # Goong co the dat ten diem theo sanh, ten trung tam o phan dia chi.
                    parts = detail.get("address","").split(",")
                    mall = next((part.strip() for part in parts if search_words(part)==search_words(target)), None)
                    if tag != "shopping" or "shopping_mall" not in detail.get("types",[]) or not mall:
                        continue
                    if not name or name[0] not in ("sanh","cong","loi","entrance","gate"):
                        continue
                    detail = dict(detail, name=mall + " – " + detail["name"])
                if airport_pickup and not set(detail.get("types",[])) & {"airport","airport_terminal"}:
                    continue
                if kind == "promenade" and "pho di bo" in " ".join(search_words(keyword)):
                    if "pho di bo" not in " ".join(name):
                        continue
                if kind == "park" and "cong vien" in " ".join(search_words(keyword)):
                    if "park" not in detail.get("types",[]) and "cong vien" not in " ".join(name):
                        continue
                if kind == "museum" and "bao tang" in " ".join(search_words(keyword)):
                    if "museum" not in detail.get("types",[]) and "bao tang" not in " ".join(name):
                        continue
                if not in_hcmc(detail["lat"], detail["lng"]):
                    continue
                if destination:
                    district = " ".join(search_words(destination))
                    is_tomtom_near = (
                        detail.get("provider") == "tomtom"
                        and distance_m(lat, lng, detail["lat"], detail["lng"]) <= 4500
                    )
                    if re.fullmatch(r"quan [0-9]+", district):
                        if not matches_district(detail["address"], destination) and not is_tomtom_near:
                            continue
                    elif not matches_area(detail["address"],destination) and not is_tomtom_near:
                        continue
                if cinema:
                    if cinema_area:
                        cinema_ok = (
                            matches_district(detail["address"], cinema_area)
                            or matches_area(detail["address"], cinema_area)
                            or (detail.get("provider") == "tomtom" and distance_m(lat, lng, detail["lat"], detail["lng"]) <= 8000)
                        )
                        if not cinema_ok:
                            continue
                    if "movie_theater" not in detail.get("types",[]) and not set(search_words(detail["name"])) & {"rap", "cinema", "cinemas", "cgv", "galaxy", "cineplex", "cinestar"}:
                        continue
                if specific:
                    if not matches_place_name(detail["name"],needed):
                        continue
                    if area and area != destination and not matches_area(detail["address"],area):
                        continue
                start_lat,start_lng = origin or (center_lat,center_lng)
                if distance_m(start_lat,start_lng,detail["lat"],detail["lng"]) > radius_km * 1000.0:
                    continue
                windows = activities.opening_windows(detail.get("opening_hours"), departure)
                if windows is None and detail.get("tomtom_hours") and departure:
                    try:
                        windows = tomtom_windows(detail.get("tomtom_hours"), date.fromisoformat(departure[:10]))
                    except (TypeError, ValueError):
                        windows = None
                official = None
                if departure:
                    try:
                        official = official_visit(
                            {"label": detail["name"], "lat": detail["lat"], "lng": detail["lng"]},
                            date.fromisoformat(departure[:10]),
                        )
                    except (TypeError, ValueError):
                        official = None
                if official and official.get("windows"):
                    windows = official["windows"]
                if windows == []:
                    continue
                rating = detail.get("rating")
                if type(rating) not in (float,int) or not 0 <= rating <= 5:
                    rating = None
                seen.add(pid)
                p_min, p_exp, p_max = TAG_DEFAULT_PRICE.get(tag, (40000, 50000, 70000))
                minutes = TAG_DEFAULT_VISIT.get(tag,45)
                if kind:
                    _, minutes, prices = activities.PROFILES[kind]
                    p_min, p_exp, p_max = [value * 1000 for value in prices]
                if tag=="nature" and search_words(target)==["thao","cam","vien"]:
                    if "zoo" not in detail.get("types",[]):
                        continue
                    minutes = 135
                    p_min, p_exp, p_max = 50000, 80000, 120000
                    kind = "zoo"
                if airport_pickup:
                    minutes = 20
                    p_min, p_exp, p_max = 0, 10000, 30000
                    kind = "airport_pickup"
                source = "CATEGORY_ESTIMATE"
                checked = ""
                offer = self.offers.get(pid)
                if offer:
                    p_min, p_exp, p_max = offer["min"], offer["expected"], offer["max"]
                    source, checked = offer["source"], offer["checked_on"]
                elif official and official.get("price") is not None:
                    p_min = p_exp = p_max = int(official["price"])
                    source = "VERIFIED"
                    checked = departure[:10] if departure else date.today().isoformat()
                places.append(
                    {
                        "place_id": pid,
                        "id": sha256(pid.encode()).hexdigest()[:32],
                        "name": detail["name"],
                        "tags": [tag],
                        "rating": rating,
                        "profile": kind,
                        "assumed_hours": windows is None,
                        "address": detail["address"],
                        "specific": bool(specific),
                        "cached": cached,
                        "lat": detail["lat"],
                        "lng": detail["lng"],
                        "visit_minutes": minutes,
                        "hours_source": "REGULAR",
                        "windows": windows or [[480, 1320]],
                        "price": {
                            "min": p_min,
                            "expected": p_exp,
                            "max": p_max,
                            "source": source,
                            "checked_on": checked,
                        },
                    }
                )
            if (cached or "RATE_LIMIT" in details) and len(places) == count_before:
                raise MapRateLimit("Goong đang giới hạn tra cứu. Không có địa điểm đã lưu phù hợp trong khu vực này.")
        return activities.distribute(places, search_tags, min(12,limit), excluded)

    def distance_matrix(
        self,
        start_lat: float,
        start_lng: float,
        places: list[dict[str, Any]],
        vehicle: str = "bike",
        offline: bool = False,
        departure=None,
    ) -> list[dict[str, Any]]:
        """Goi Goong Distance Matrix V2 (GET /v2/distancematrix), co du phong Haversine."""
        nodes = [{"id": "START", "lat": start_lat, "lng": start_lng}] + [
            {"id": p["id"], "lat": p["lat"], "lng": p["lng"]} for p in places
        ]
        if not offline and vehicle in ("walk", "car", "bike") and len(nodes)>1:
            matrix = self.tomtom_matrix(nodes, vehicle, departure)
            if matrix:
                return matrix
        def get_row(i):
            # Đi bộ dùng đồ thị cục bộ 5 km/h, không lấy thời gian xe máy.
            if offline or vehicle in ("walk", "walking"):
                return None
            orig = nodes[i]
            edges = []
            dests = [n for j, n in enumerate(nodes) if j != i]
            if not dests:
                return []
            origin_str = f"{orig['lat']},{orig['lng']}"
            dest_str = "|".join(f"{d['lat']},{d['lng']}" for d in dests)
            try:
                data = self._get_json(
                    "/v2/distancematrix",
                    {"origins": origin_str, "destinations": dest_str, "vehicle": vehicle},
                )
                rows = data.get("rows") or []
                elements = rows[0].get("elements", []) if rows else []
                if len(elements) != len(dests):
                    raise ValueError("Incomplete distance matrix")
                for dest, elem in zip(dests, elements):
                    if elem.get("status") == "OK" and "duration" in elem:
                        sec = int(elem["duration"].get("value", 0))
                        mins = max(1, math.ceil(sec / 60.0))
                        edge = {"from": orig["id"], "to": dest["id"], "status": "OK", "minutes": mins}
                        meters = elem.get("distance",{}).get("value")
                        if type(meters) in (float,int) and meters >= 0:
                            edge["meters"] = meters
                        edges.append(edge)
                    else:
                        edges.append({"from": orig["id"], "to": dest["id"], "status": "NO_ROUTE"})
            except (OSError, RuntimeError, ValueError, TypeError, KeyError):
                return None
            return edges

        with ThreadPoolExecutor(max_workers=4) as pool:
            rows = list(pool.map(get_row, range(len(nodes))))
        if any(row is None for row in rows) and not offline and vehicle == "bike" and len(nodes) > 1:
            tt_bike = self.tomtom_matrix(nodes, "bike", departure)
            if tt_bike:
                return tt_bike
        if any(row is None for row in rows):
            exe = Path(find_core_exe())
            local = exe.with_name("local_graph" + exe.suffix)
            speed = SPEED["walk" if vehicle == "walking" else vehicle]
            payload = {"nodes": [{"id": n["id"], "lat": n["lat"], "lng": n["lng"]} for n in nodes],
                       "speed": speed}
            estimated = {}
            if local.is_file():
                proc = subprocess.run([str(local)], input=json.dumps(payload).encode(),
                                      capture_output=True, timeout=10)
                if proc.returncode == 0:
                    estimated = {(e["from"], e["to"]): e for e in json.loads(proc.stdout)}
            for i, row in enumerate(rows):
                if row is not None:
                    continue
                a = nodes[i]
                rows[i] = []
                for b in nodes:
                    if a is b:
                        continue
                    edge = estimated.get((a["id"], b["id"]))
                    if not edge or edge["status"] != "OK":
                        meters = distance_m(a["lat"],a["lng"],b["lat"],b["lng"])
                        edge = {"from": a["id"], "to": b["id"], "status":"OK",
                                "minutes": max(1,math.ceil(meters * 60 / (speed * 1000)))}
                    edge["estimated"] = True
                    rows[i].append(edge)
        return [edge for row in rows for edge in row]

    def rain_advice(self, req, route):
        if not self.api_key or not {"nature","checkin"}.intersection(req["required_interests"]):
            return ""
        if not (10.35 <= req["start_lat"] <= 11.2 and 106.35 <= req["start_lng"] <= 107):
            return ""
        # Chi gui toa do chung cua thanh pho, khong gui dia chi hay noi dung chat.
        url = ("https://api.open-meteo.com/v1/forecast?latitude=10.78&longitude=106.70"
               "&hourly=precipitation_probability&timezone=Asia%2FHo_Chi_Minh")
        try:
            hourly = self.cache.get("weather:hcm")
            if hourly is None:
                with urllib.request.urlopen(url,timeout=3) as response:
                    hourly = json.load(response)["hourly"]
                self.cache.put("weather:hcm",hourly,1800)
            start = datetime.fromisoformat(req["departure_at"]).replace(tzinfo=None)
            end = start + timedelta(minutes=route["total_min"])
            chances = []
            for hour, value in zip(hourly["time"],hourly["precipitation_probability"]):
                if start.replace(minute=0,second=0) <= datetime.fromisoformat(hour) <= end and value is not None:
                    chances.append(value)
            if chances and max(chances) >= 60:
                return f"Open-Meteo dự báo khả năng mưa tại TP.HCM tới {max(chances)}% trong lịch. Bạn có thể đổi điểm ngoài trời sang bảo tàng."
        except (OSError,ValueError,TypeError,KeyError):
            pass
        return ""

    def tomtom_matrix(self, nodes, vehicle, departure):
        key = os.getenv("TOMTOM_API_KEY", "").strip()
        if not key:
            return []
        points = [{"point":{"latitude":n["lat"], "longitude":n["lng"]}} for n in nodes]
        options = {"travelMode":"pedestrian", "traffic":"historical"}
        if vehicle == "bike":
            options = {"travelMode":"motorcycle", "traffic":"historical"}
        elif vehicle == "car":
            depart = "now"
            if departure:
                planned = datetime.fromisoformat(departure)
                if planned.tzinfo and planned > datetime.now(timezone.utc):
                    depart = planned.isoformat()
            options = {"travelMode":"car", "traffic":"live", "departAt":depart}
        payload = json.dumps(dict(origins=points, destinations=points, options=options)).encode()
        cache_key = "matrix:" + sha256(payload).hexdigest()
        result = self.cache.get(cache_key)
        try:
            if result is None:
                url = "https://api.tomtom.com/routing/matrix/2?" + urllib.parse.urlencode({"key":key})
                request = urllib.request.Request(url, data=payload, headers={"Content-Type":"application/json"})
                with urllib.request.urlopen(request,timeout=self.timeout) as response:
                    result = json.load(response)
            edges = {}
            for item in result["data"]:
                i, j = item["originIndex"], item["destinationIndex"]
                if not (0 <= i < len(nodes) and 0 <= j < len(nodes)):
                    return []
                if i == j:
                    continue
                summary = item.get("routeSummary")
                edge = {"from":nodes[i]["id"], "to":nodes[j]["id"], "status":"NO_ROUTE"}
                if summary:
                    edge.update(status="OK", minutes=max(1,math.ceil(summary["travelTimeInSeconds"]/60)),
                                meters=summary["lengthInMeters"], traffic=vehicle=="car")
                elif item.get("detailedError",{}).get("code") != "NO_ROUTE_FOUND":
                    return []
                edges[i,j] = edge
            if len(edges) != len(nodes)*(len(nodes)-1):
                return []
            self.cache.put(cache_key,result,300 if vehicle=="car" else 86400)
            return list(edges.values())
        except (ValueError, OSError, KeyError, TypeError, IndexError):
            return []

    def tomtom_path(self, waypoints, mode="pedestrian", departure=None):
        return self._tomtom_route(waypoints, mode, departure).get("geometry", [])

    def tomtom_minutes(self, waypoints, mode):
        route = self._tomtom_route(waypoints, mode)
        if route.get("status") == "NO_ROUTE":
            return "NO_ROUTE"
        seconds = route.get("seconds")
        if type(seconds) in (int, float) and 0 <= seconds <= 86400:
            return math.ceil(seconds / 60)
        return None

    def _tomtom_route(self, waypoints, mode, departure=None):
        """Lay tuyen TomTom qua cac diem theo dung thu tu nguoi dung chon."""
        key = os.getenv("TOMTOM_API_KEY", "").strip()
        if not key or len(waypoints) < 2:
            return {}
        locations = ":".join(f"{lat:.6f},{lng:.6f}" for lat, lng in waypoints)
        params = {"travelMode": mode, "traffic": "false"}
        if mode == "car":
            params["traffic"] = "true"
            planned = datetime.fromisoformat(departure) if departure else None
            if planned and planned.tzinfo and planned > datetime.now(timezone.utc):
                params["departAt"] = planned.isoformat()
        cache_key = "tomtom-route:" + sha256((locations+str(params)).encode()).hexdigest()
        cached = self.cache.get(cache_key)
        if cached:
            return cached
        query = urllib.parse.urlencode(dict(params, key=key))
        url = f"https://api.tomtom.com/routing/1/calculateRoute/{locations}/json?{query}"
        try:
            with urllib.request.urlopen(url, timeout=self.timeout) as response:
                route = json.load(response)["routes"][0]
            legs = route["legs"]
            if len(legs) != len(waypoints) - 1:
                return {}
            geometry = []
            for leg in legs:
                if not leg["points"]:
                    return {}
                for point in leg["points"]:
                    coords = [point["longitude"], point["latitude"]]
                    if not geometry or geometry[-1] != coords:
                        geometry.append(coords)
        except urllib.error.HTTPError as error:
            # Chi bao khong co duong neu TomTom tra ma xac nhan.
            try:
                code = json.load(error)["detailedError"]["code"]
                if code in ("NO_ROUTE_FOUND", "MAP_MATCHING_FAILURE"):
                    return {"status": "NO_ROUTE"}
            except (OSError, ValueError, KeyError, TypeError):
                pass
            return {}
        except (OSError, ValueError, KeyError, IndexError, TypeError):
            return {}
        if len(geometry) < 2:
            return {}
        result = {
            "geometry": geometry,
            "seconds": route.get("summary", {}).get("travelTimeInSeconds"),
        }
        self.cache.put(cache_key, result, 300 if mode == "car" else 86400)
        return result

    def route_lines(self, points, vehicle, departure=None):
        """Giu tung chang thanh cong, chi danh dau chang thieu du lieu."""
        mode = {"bike":"motorcycle", "car":"car", "walk":"pedestrian"}[vehicle]
        prefer_tomtom = bool(os.getenv("TOMTOM_API_KEY", "").strip()) or vehicle == "walk" or (vehicle == "car" and departure)
        if prefer_tomtom:
            full = self.tomtom_path(points, mode, departure)
            if len(full) >= 2:
                return {"route_geometry": full}

        segments = []
        for start, end in zip(points, points[1:]):
            pair = [start, end]
            line = []
            if vehicle != "walk":
                line = self.direction_polyline(pair,vehicle)
            if len(line) < 2:
                line = self.tomtom_path(pair, mode, departure)
            segments.append(line if len(line) >= 2 else [])

        # Khong noi tat hai chang cach nhau boi mot chang thieu.
        if not all(segments):
            return {"route_geometry": [], "route_segments": segments}
        full = []
        for line in segments:
            if full and full[-1] == line[0]:
                full.extend(line[1:])
            else:
                full.extend(line)
        return {"route_geometry":full, "route_segments":segments}

    def direction_polyline(
        self,
        waypoints: list[tuple[float, float]],
        vehicle: str = "bike",
    ) -> list[list[float]]:
        """Goi Goong Direction API V2 (GET /v2/direction) lay danh sach [lng, lat] bam duong pho."""
        if len(waypoints) < 2:
            return []
        if vehicle == "walk":
            return self.tomtom_path(waypoints)
        full_coords: list[list[float]] = []
        for idx in range(len(waypoints) - 1):
            lat1, lng1 = waypoints[idx]
            lat2, lng2 = waypoints[idx + 1]
            seg: list[list[float]] = []
            try:
                data = self._get_json(
                    "/v2/direction",
                    {
                        "origin": f"{lat1},{lng1}",
                        "destination": f"{lat2},{lng2}",
                        "vehicle": vehicle,
                    },
                )
                routes = data.get("routes") or []
                if routes:
                    encoded = routes[0].get("overview_polyline", {}).get("points", "")
                    if encoded:
                        seg = decode_polyline(encoded)
            except Exception:
                seg = []
            if not seg:
                return []  # Giao diện sẽ ghi rõ đường nối minh họa.
            if full_coords and seg and full_coords[-1] == seg[0]:
                full_coords.extend(seg[1:])
            else:
                full_coords.extend(seg)
        return full_coords


def decode_polyline(encoded: str) -> list[list[float]]:
    """Giai ma chuoi Encoded Polyline cua Goong/Google thanh mang [lng, lat] cho GeoJSON."""
    coords: list[list[float]] = []
    index = 0
    lat = 0
    lng = 0
    n = len(encoded)
    while index < n:
        shift = 0
        result = 0
        while True:
            b = ord(encoded[index]) - 63
            index += 1
            result |= (b & 0x1F) << shift
            shift += 5
            if b < 0x20:
                break
        lat += ~(result >> 1) if (result & 1) else (result >> 1)

        shift = 0
        result = 0
        while True:
            b = ord(encoded[index]) - 63
            index += 1
            result |= (b & 0x1F) << shift
            shift += 5
            if b < 0x20:
                break
        lng += ~(result >> 1) if (result & 1) else (result >> 1)
        coords.append([lng / 1e5, lat / 1e5])
    return coords

