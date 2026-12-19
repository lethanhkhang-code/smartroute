"""Tra cứu địa điểm cục bộ và gọi chỉ mục tọa độ C++."""
import atexit
import time
import json
import os
import urllib.request
from urllib.parse import quote
import subprocess
from pathlib import Path
from urllib.parse import urlsplit
from hashlib import sha256

from .core import find_core_exe
from .maps import MapRateLimit
from .schema import distance_m
from .cache import Trie, normalize


def google_search(text):
    """Gọi trực tiếp khi người dùng yêu cầu. Không đưa phản hồi Google vào cache."""
    api_key = os.getenv("GOOGLE_PLACES_API_KEY")
    if not api_key:
        raise ValueError("Chưa có GOOGLE_PLACES_API_KEY. Bạn vẫn có thể lưu liên kết chia sẻ.")
    if not 2 <= len(text.strip()) <= 200:
        raise ValueError("Nhập tên quán và khu vực.")
    request = urllib.request.Request(
        "https://places.googleapis.com/v1/places:searchText",
        data=json.dumps({"textQuery":text, "languageCode":"vi", "pageSize":5}).encode(),
        headers={"Content-Type":"application/json","X-Goog-Api-Key":api_key,
                 "X-Goog-FieldMask":"places.id,places.displayName,places.formattedAddress,places.attributions"})
    try:
        with urllib.request.urlopen(request, timeout=10) as response:
            items = json.load(response).get("places", [])
    except OSError as error:
        raise RuntimeError("Chưa truy cập được Google Places. Kiểm tra khóa và quyền Text Search.") from error
    return {"items":items}


def google_info(data):
    key = os.getenv("GOOGLE_PLACES_API_KEY")
    if not key:
        raise ValueError("Chưa cấu hình Google Places.")
    gid = data.get("google_id")
    fields = ("displayName,formattedAddress,location,rating,userRatingCount,nationalPhoneNumber,"
              "websiteUri,currentOpeningHours,regularOpeningHours,googleMapsUri,attributions")
    url = "https://places.googleapis.com/v1/places"
    headers = {"X-Goog-Api-Key":key, "Content-Type":"application/json"}
    if gid:
        headers["X-Goog-FieldMask"] = fields
        request = urllib.request.Request(url + "/" + quote(gid, safe="") + "?languageCode=vi",headers=headers)
    else:
        headers["X-Goog-FieldMask"] = ",".join("places."+field for field in fields.split(","))
        query = {"textQuery":data["name"] + " " + data.get("address",""),"languageCode":"vi","pageSize":5}
        request = urllib.request.Request(url+":searchText",data=json.dumps(query).encode(),headers=headers)
    try:
        with urllib.request.urlopen(request,timeout=10) as response:
            result = json.load(response)
    except OSError as exc:
        raise RuntimeError("Không tải được thông tin Google Places.") from exc
    if gid:
        return result
    # Chi nhan mot ket qua trung ten va gan toa do de tranh nham chi nhanh.
    def words(text):
        return "".join(ch for ch in normalize(text) if ch.isalnum())
    matches = []
    for candidate in result.get("places", []):
        loc = candidate.get("location")
        if not loc or words(candidate.get("displayName",{}).get("text","")) != words(data["name"]):
            continue
        if distance_m(float(data["lat"]),float(data["lng"]),loc["latitude"],loc["longitude"]) <= 100:
            matches.append(candidate)
    if len(matches) != 1:
        raise ValueError("Chưa xác nhận đúng chi nhánh trên Google Maps.")
    return matches[0]


def resolve_map_point(maps, data):
    """Nhãn bản đồ có thể chỉ có tên và tọa độ. Chỉ ghép khi xác nhận được vị trí."""
    lat, lng = float(data["lat"]), float(data["lng"])
    if not (-90 <= lat <= 90 and -180 <= lng <= 180):
        raise ValueError("Tọa độ không hợp lệ.")
    name = str(data.get("name") or "")[:200]
    def key(value):
        return "".join(c for c in normalize(value) if c.isalnum())

    if name and not data.get("pin"):
        try:
            candidates = maps.autocomplete(name, lat, lng, limit=5)
            matches = {}
            for candidate in candidates[:5]:
                label = candidate.get("description","").split(",")[0]
                pid = candidate.get("place_id")
                if not pid or key(label) != key(name.split(",")[0]):
                    continue
                detail = maps.place_detail(pid)
                if detail and distance_m(lat,lng,detail["lat"],detail["lng"]) <= 200:
                    matches[pid] = detail
            if len(matches)==1:
                pid, place = next(iter(matches.items()))
                return {**goong_info(maps,pid), "place_id":pid,"address":place["address"]}
        except (MapRateLimit, OSError, RuntimeError):
            tt_items = maps.tomtom_places(name, lat, lng, radius_km=1.0, limit=5)
            matches = {
                it["place_id"]: it for it in tt_items
                if key(it["name"].split(",")[0]) == key(name.split(",")[0])
                and distance_m(lat, lng, it["lat"], it["lng"]) <= 200
            }
            if len(matches) == 1:
                pid, place = next(iter(matches.items()))
                return {**goong_info(maps, pid), "place_id": pid, "address": place["address"]}

    try:
        results = maps._get_json("/v2/geocode", {"latlng":f"{lat:.6f},{lng:.6f}"}).get("results") or []
    except (MapRateLimit, OSError, RuntimeError):
        rev = maps.tomtom_reverse_geocode(lat, lng)
        if rev and rev.get("address"):
            return {"nearby": rev["address"], "unmatched": True, "provider": "TomTom"}
        return {"unmatched": True}
    for item in results:
        loc = item.get("geometry",{}).get("location",{})
        if "lat" not in loc or "lng" not in loc:
            continue
        if distance_m(lat,lng,loc["lat"],loc["lng"]) > 200:
            continue
        if name and key(name)==key(item.get("name") or "") and item.get("place_id"):
            return {**goong_info(maps,item["place_id"]), "place_id":item["place_id"],
                    "address":item.get("formatted_address")}
        return {"nearby":item.get("formatted_address"),"unmatched":True}
    return {"unmatched":True}


def goong_info(maps, pid):
    if not isinstance(pid,str) or not 1 <= len(pid) <= 1024:
        raise ValueError("Mã địa điểm không hợp lệ.")
    if pid.startswith("tomtom:") or pid.startswith("hcmc:"):
        detail = maps.place_detail(pid) or maps.cache.get("place:" + pid) or {}
        if not detail:
            raise ValueError("Không có thông tin bổ sung.")
        return {
            "category": None,
            "address": detail.get("address"),
            "area": "",
            "code": None,
            "url": None,
            "phone": None,
            "rating": detail.get("rating"),
            "website": None,
            "hours": None,
            "provider": "SmartRoute" if pid.startswith("hcmc:") else "TomTom",
        }
    item = maps._get_json("/v2/place/detail", {"place_id":pid}).get("result") or {}
    if not item:
        raise ValueError("Không có thông tin bổ sung.")
    types = item.get("types") or []
    labels = {"restaurant":"Quán ăn / Nhà hàng","cafe":"Quán cà phê","bakery":"Tiệm bánh",
              "bar":"Quán bar","food":"Ăn uống","park":"Công viên","museum":"Bảo tàng",
              "shopping_mall":"Trung tâm thương mại","store":"Cửa hàng","lodging":"Lưu trú"}
    labels.update({"hospital":"Bệnh viện","pharmacy":"Nhà thuốc","doctor":"Phòng khám",
        "dentist":"Nha khoa","university":"Trường đại học","school":"Trường học",
        "library":"Thư viện","bank":"Ngân hàng","atm":"ATM","gas_station":"Trạm xăng",
        "bus_station":"Bến xe","train_station":"Ga tàu","airport":"Sân bay","parking":"Bãi đỗ xe",
        "church":"Nhà thờ","place_of_worship":"Cơ sở tôn giáo","tourist_attraction":"Điểm tham quan",
        "supermarket":"Siêu thị","convenience_store":"Cửa hàng tiện lợi","market":"Chợ",
        "gym":"Phòng tập","stadium":"Sân vận động","movie_theater":"Rạp chiếu phim",
        "post_office":"Bưu điện","police":"Công an","spa":"Spa","zoo":"Vườn thú",
        "amusement_park":"Khu vui chơi","route":"Đường phố",
        "apartment_building":"Khu căn hộ","historical_landmark":"Di tích lịch sử",
        "landmark":"Địa danh","hotel":"Khách sạn","bus_stop":"Trạm xe buýt",
        "airport_terminal":"Nhà ga sân bay","railway_station":"Ga tàu",
        "primary_school":"Trường tiểu học","secondary_school":"Trường trung học",
        "kindergarten":"Trường mẫu giáo","local_government_office":"Cơ quan hành chính",
        "book_store":"Nhà sách","clothing_store":"Cửa hàng thời trang",
        "electronics_store":"Cửa hàng điện tử","hair_care":"Tiệm tóc","beauty_salon":"Thẩm mỹ viện",
        "fitness_center":"Trung tâm thể hình","cinema":"Rạp chiếu phim","art_gallery":"Phòng tranh",
        "cemetery":"Nghĩa trang","veterinary_care":"Thú y","car_repair":"Sửa chữa xe"})
    area = item.get("compound") or {}
    return {"category":next((labels[t] for t in types if t in labels),None),
            "address":item.get("formatted_address"),
            "area":", ".join(dict.fromkeys(area[k] for k in ("commune","district","province") if area.get(k))),
            "code":(item.get("plus_code") or {}).get("global_code"),
            "url":item.get("url"), "phone":item.get("formatted_phone_number"),
            "rating":item.get("rating"), "website":item.get("website"),
            "hours":(item.get("opening_hours") or {}).get("weekday_text")}


class PlaceBrowser:
    def __init__(self, maps):
        self.maps = maps
        self.cache = maps.cache
        self.worker = None
        self.version = -1
        self.items = []
        with self.cache.lock, self.cache.db:
            self.cache.db.execute("CREATE TABLE IF NOT EXISTS bookmarks (id TEXT PRIMARY KEY, data TEXT NOT NULL)")
        atexit.register(self.close)

    def close(self):
        if self.worker:
            self.worker.stdin.close()
            self.worker.wait(timeout=5)
            self.worker.stdout.close()
            self.worker = None

    def bookmark(self, data):
        item = data["item"]
        name = str(item["name"]).strip()
        if not 1 <= len(name) <= 200:
            raise ValueError("Tên địa điểm không hợp lệ.")
        url = item.get("google_url")
        if item.get("google_id"):
            gid = quote(str(item["google_id"]), safe="")
            url = "https://www.google.com/maps/search/?api=1&query=" + quote(name) + "&query_place_id=" + gid
        if url:
            u = urlsplit(url)
            if len(url)>2048 or u.scheme!="https" or not (
                u.netloc in ("maps.app.goo.gl","maps.google.com","maps.google.com.vn") or
                (u.netloc in ("www.google.com","google.com","www.google.com.vn","google.com.vn","goo.gl")
                 and u.path.startswith("/maps"))):
                raise ValueError("Hãy dán liên kết Google Maps hợp lệ.")
            pid = "google:" + sha256((gid if item.get("google_id") else url).encode()).hexdigest()
            saved = dict(name=name,google_url=url,place_id=pid)
            if item.get("google_id"):
                saved["google_id"] = item["google_id"]
        else:
            lat, lng = float(item["lat"]),float(item["lng"])
            if not (-90<=lat<=90 and -180<=lng<=180):
                raise ValueError("Tọa độ không hợp lệ.")
            pid = str(item.get("place_id") or item.get("id") or "")
            if not pid or len(pid)>1024 or pid.startswith("google:"):
                raise ValueError("Mã địa điểm không hợp lệ.")
            saved = dict(place_id=pid,name=name,address=str(item.get("address",""))[:400],lat=lat,lng=lng)
        with self.cache.lock, self.cache.db:
            if type(data.get("save")) is not bool:
                raise ValueError("Thiếu lựa chọn lưu địa điểm.")
            if data["save"]:
                self.cache.db.execute("INSERT OR REPLACE INTO bookmarks VALUES (?,?)",(pid,json.dumps(saved)))
            else:
                self.cache.db.execute("DELETE FROM bookmarks WHERE id=?",(pid,))
            self.version = -1
        return {"item":dict(saved,saved=data.get("save") is True)}

    def refresh(self):
        now = time.time()
        if self.version == self.cache.version and now < self.expiry:
            return
        self.expiry = float("inf")
        self.trie = Trie()
        places = {}
        for (raw,) in self.cache.db.execute("SELECT data FROM bookmarks ORDER BY rowid DESC"):
            p = json.loads(raw)
            places[p["place_id"]] = dict(p,saved=True)
        for raw,expiry in self.cache.db.execute(
                "SELECT value,expiry FROM cache WHERE key LIKE 'place:%' AND expiry>? ORDER BY expiry DESC",(now,)):
            self.expiry = min(self.expiry,expiry)
            p = json.loads(raw)
            places.setdefault(p["place_id"],p)
        self.items = list(places.values())
        for i,p in enumerate(self.items):
            self.trie.insert(p["name"],i)
        self.version = self.cache.version
        self.dirty = True

    def region(self, bounds):
        if not self.worker or self.worker.poll() is not None:
            core = Path(find_core_exe())
            self.worker = subprocess.Popen([str(core.with_name("place_index"+core.suffix))],
                stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True,encoding="utf-8")
            self.dirty = True
        query = {"bounds":bounds}
        if self.dirty:
            self.slots = [p for p in self.items if "lat" in p]
            query["points"] = [[p["lat"],p["lng"],p["place_id"]] for p in self.slots]
        self.worker.stdin.write(json.dumps(query)+"\n")
        self.worker.stdin.flush()
        indices = json.loads(self.worker.stdout.readline())
        if indices is None:
            raise ValueError("Khung bản đồ không hợp lệ.")
        self.dirty = False
        return [self.slots[i] for i in indices]

    def search(self, data):
        text = str(data.get("text","")).strip()
        mode = data.get("mode","search")
        with self.cache.lock:
            self.refresh()
            if mode=="region":
                items = self.region(data["bounds"])
                return {"items":items[:80],"total":len(items)}
            if mode=="saved":
                return {"items":[p for p in self.items if p.get("saved")]}
            if mode=="status":
                return {"google_enabled":bool(os.getenv("GOOGLE_PLACES_API_KEY")), "saved":any(p["place_id"]==data.get("id") and p.get("saved") for p in self.items)}
            ids = self.trie.prefix(text)
            if ids:
                return {"items":[self.items[i] for i in ids],"source":"Trie"}
        if len(normalize(text))<2:
            return {"items":[]}
        results = self.maps.suggest(text,float(data.get("lat",10.7769)),float(data.get("lng",106.6955)))
        return {"items":results,"source":"Goong"}
