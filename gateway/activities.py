"""Quy tac H2. Cac khoang gia la uoc tinh, khong phai bao gia cua co so."""
import re
from datetime import datetime

# Tu khoa, thoi gian ghe (phut), gia min/du kien/max (nghin dong moi nguoi).
PROFILES = {
    "cinema": ("rạp chiếu phim", 135, (80, 120, 180)),
    "hotpot": ("lẩu", 90, (150, 220, 350)),
    "buffet": ("buffet", 105, (200, 300, 500)),
    "park": ("công viên", 45, (0, 10, 30)),
    "coffee": ("quán cà phê", 60, (35, 55, 100)),
    "museum": ("bảo tàng", 75, (20, 50, 100)),
    "promenade": ("phố đi bộ", 45, (0, 10, 30)),
    "shopping": ("trung tâm thương mại", 90, (0, 50, 100)),
}
DEFAULTS = {"nature":"park", "history":"museum", "checkin":"promenade",
            "shopping":"shopping", "cafe":"coffee"}

def profile(tag, words):
    if tag == "entertainment" and ("phim" in words or "cinema" in words):
        return "cinema"
    if tag == "food":
        if "buffet" in words:
            return "buffet"
        if "lau" in words:
            return "hotpot"
    return DEFAULTS.get(tag)

def opening_windows(hours, departure):
    # Du lieu periods danh so Chu nhat la 0. Tach ca qua dem tai nua dem.
    if not isinstance(hours, dict) or not isinstance(hours.get("periods"), list) or not hours["periods"] or not departure:
        return None
    day = (datetime.fromisoformat(departure).weekday() + 1) % 7
    windows = []
    for period in hours["periods"]:
        if not isinstance(period,dict):
            return None
        start, end = period.get("open"), period.get("close")
        if not isinstance(start,dict) or not isinstance(end,dict):
            return None
        segments = []
        for value in (start, end):
            clock = str(value.get("time", ""))
            if not re.fullmatch(r"(?:[01][0-9]|2[0-3])[0-5][0-9]", clock) or value.get("day") not in range(7):
                return None
            segments.append(value["day"]*1440 + int(clock[:2])*60 + int(clock[2:]))
        left, right = segments
        if right <= left:
            right += 7*1440
        for offset in (day*1440, (day+7)*1440):
            a, b = max(0,left-offset), min(1440,right-offset)
            if a < b:
                windows.append([a,b])
    merged = []
    for a,b in sorted(windows):
        if merged and a <= merged[-1][1]:
            merged[-1][1] = max(merged[-1][1], b)
        else:
            merged.append([a,b])
    return merged

def distribute(places, tags, limit, excluded):
    # Chia deu truoc, sau do dung cho trong cho nhom con ung vien.
    buckets = {tag: [] for tag in tags}
    seen = set(excluded)
    for p in places:
        if p["id"] not in seen:
            buckets[p["tags"][0]].append(p)
            seen.add(p["id"])
    result = []
    for index in range(limit):
        for group in buckets.values():
            if index < len(group):
                result.append(group[index])
                if len(result) == limit:
                    return result
    return result

def clarify(req):
    if not req.get("start_label"):
        return "Bạn muốn xuất phát từ đâu?"
    if not req.get("required_interests") and not req.get("preferred_interests") and not req.get("dish") and not req.get("venue"):
        return "Bạn muốn đi ăn, uống cà phê, xem phim hay ghé địa điểm nào?"
    if len(req["required_interests"]) > req["max_stops"]:
        return "Bạn muốn giữ những hoạt động nào? Mỗi lịch hỗ trợ tối đa 4 điểm."
    if req.get("ask_time"):
        return "Bạn muốn khởi hành lúc mấy giờ và có bao lâu?"
    return ""

def estimate_extras(req, route):
    # Tach chi phi di lai khoi gia tai dia diem va ngan sach cua Core.
    count = len(route["stops"])
    vehicle = req["vehicle"]
    charge = {"bike":5000, "car":20000, "walk":0}[vehicle]
    parking = count * charge
    meters = sum(s.get("road_meters",0) for s in route["stops"])
    rate = {"bike":600, "car":2000, "walk":0}[vehicle]
    fuel = round(meters * rate / 1000) if all("road_meters" in s for s in route["stops"]) else None
    reserve = round(req["budget"] * 0.1)
    extra = parking + (fuel or 0)
    route["expenses"] = dict(parking=parking, fuel=fuel, suggested_reserve=reserve,
                            estimated_total=route["total_cost"]+extra)
    if vehicle != "walk":
        note = f"Ước tính một xe, gửi xe {parking:,}đ"
        if fuel is not None:
            note += f", nhiên liệu {fuel:,}đ"
        note += ". Các khoản này tính riêng với giá tại điểm ghé."
        route["warnings"].append(note)
    if route["total_cost"] + extra + reserve > req["budget"]:
        route["warnings"].append("Ngân sách có thể thiếu nếu tính thêm di chuyển và dự phòng 10%.")


def reason_message(route):
    messages = {
        "TIME_TOO_SHORT":"Không đủ thời gian di chuyển và ghé các điểm. Bạn muốn tăng thời lượng hay bỏ bớt một điểm?",
        "OVER_BUDGET":"Chi phí vượt ngân sách. Bạn muốn giảm số điểm hay tăng ngân sách?",
        "NO_ROUTE":"Chưa có đường đi phù hợp với thứ tự đã chọn. Thử đổi phương tiện hoặc thứ tự ghé.",
        "TRAVEL_MISSING":"Thiếu thời gian di chuyển giữa các điểm. Hãy thử lại khi có kết nối.",
        "PRICE_UNVERIFIED":"Chưa có đủ giá xác minh. Bạn có chấp nhận giá ước tính không?",
        "WAIT_TOO_LONG":"Thời gian chờ vượt giới hạn. Bạn muốn đổi giờ khởi hành không?",
        "CLOSED":"Địa điểm đóng cửa vào giờ dự kiến. Hãy đổi giờ hoặc chọn điểm khác.",
        "MEAL_WINDOW_MISSED":"Không kịp khung giờ ăn đã chọn. Bạn muốn đổi giờ ăn không?",
        "PRICE_UNKNOWN":"Chưa đủ thông tin chi phí. Bạn muốn đổi điểm nào?",
        "HOURS_UNKNOWN":"Chưa rõ giờ mở cửa. Bạn muốn chọn điểm khác không?",
        "SNAP_FAILED":"Không ghép được điểm với đường đi. Bạn có thể chọn lại vị trí trên bản đồ.",
        "NO_FEASIBLE_PLAN":"Không tìm được địa điểm phù hợp. Bạn muốn đổi khu vực hay mở rộng bán kính?",
        "REQUIRED_MISSING":"Thiếu địa điểm cho một hoạt động bắt buộc. Bạn muốn đổi hoạt động nào?",
    }
    return messages.get(route.get("reason"), route.get("message") or "Hãy thử đổi thời gian hoặc khu vực tìm kiếm.")
