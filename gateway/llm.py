"""N1 - Phân tích yêu cầu và diễn đạt kết quả bằng Gemini."""

from __future__ import annotations

import json
import os
import urllib.request
import urllib.error
from urllib.parse import quote
from datetime import datetime
from typing import Any

from .schema import ALLOWED_TAGS, load_env, normalize_categories

SYSTEM_PARSE = f"""Ban la bo phan tich yeu cau lap lo trinh du lich va an uong.
Hay tra ve DUNG MOT DOI TUONG JSON hop le (khong kem markdown) gom cac truong:
- categories: mang cac nhu cau dia diem BAT BUOC, toi da 8 muc. Moi muc la {{"tag":"food", "dish":"phở", "venue":"", "area":""}}; tag thuoc {ALLOWED_TAGS}. Tach rieng tung mon/quan/loai dia diem, khong ghep nhieu ten vao mot chuoi. Vi du "ăn phở rồi uống cà phê và đi công viên" => ba muc tag food, cafe, nature; chi muc food co dish="phở". Hai quan cu the phai la hai muc rieng ke ca cung tag. Nhu cau tuy chon chi cho vao preferred_interests. Khong bia ten quan. Khi doi chu de thay mang, khi them nhu cau thi them muc, khi chi sua gio/ngan sach giu mang cu. Neu khong co nhu cau dia diem thi [].
- Khi categories co nhieu muc, dish/venue/area cap ngoai de rong, min_stops it nhat bang so muc (toi da 4 diem hien duoc ho tro), max_stops khong nho hon min_stops. Khong ap quy tac mot quan cho ca yeu cau nhieu muc.
- dish: ten mon an cu the, co dau, sua loi chinh ta ("bánh tránh" -> "bánh tráng"), hoac chuoi rong. Khong dien "quan an" hay "ca phe" chung chung.
- venue: ten rieng quan dich, khong kem mon va dia chi, hoac chuoi rong. area: duong/khu vuc cua quan dich, hoac chuoi rong. Khong lay dia chi dich lam diem xuat phat.
- Vi du "ăn bánh tránh trộn quán tôm tít chỗ đình phong phú" => dish="bánh tráng trộn", venue="Tôm Tít", area="Đình Phong Phú", required_interests=["food"]. Khi tim quan gan diem xuat phat hay quan khac, xoa venue va area, cap nhat dish theo tin moi. Khi doi chu de xoa ca ba. Khi chi sua gio/ngan sach, giu yeu cau cu.
- Neu chi tim mot quan/mon, min_stops=max_stops=1. "ngon" khong tu suy ra min_rating. Chi dat min_rating khi nguoi dung ghi ro so sao.
- radius_explicit: true neu nguoi dung gioi han ban kinh bang so km, mac dinh false.
- start_label: ten dia diem xuat phat (mac dinh "Dinh Độc Lập, TP.HCM" neu khong noi ro)
- destination_label: ten diem ket thuc chuyen di neu nguoi dung noi ro, null neu khong co. Khong nham voi cac diem muon ghe.
- departure_at: ISO-8601 co mui gio +07:00 (vi du "2026-12-18T09:00:00+07:00")
- time_minutes: tong so phut di (so nguyen 15..1440, mac dinh 180)
- budget: ngan sach VND (so nguyen >= 0, vi du "toi da 250k" -> 250000, mac dinh 300000)
- budget_scope: "WHOLE_GROUP" hoac "PER_PERSON" (mac dinh "WHOLE_GROUP")
- budget_mode: "FLEXIBLE" hoac "STRICT" (mac dinh "FLEXIBLE")
- party_size: so nguoi (so nguyen >= 1, mac dinh 1)
- min_stops: so diem dung toi thieu (mac dinh 1)
- max_stops: so diem dung toi da 1..4 (vi du "toi da 4 diem" -> 4, KHONG nham voi budget)
- min_rating: so thuc 0..5 hoac null
- max_distance_km: ban kinh km (so thuc > 0, mac dinh 15.0)
- policy: "BALANCED" | "COST" | "RATING" (mac dinh "BALANCED")
- required_interests: mang cac tag bat buoc trong {ALLOWED_TAGS}
- preferred_interests: mang cac tag uu tien trong {ALLOWED_TAGS} (khong trung required_interests)
- Khi nguoi dung yeu cau A va B, dat ca hai vao required_interests. Chi dung preferred_interests khi noi ro la khong bat buoc.
- meal_windows: mang rong [] hoac danh sach {{"meal":"LUNCH","tag":"food","start":660,"end":840}}
- max_wait_minutes: so phut cho toi da (mac dinh 15)
- optimize_distance: boolean, mac dinh true khi co nhieu nhu cau. Chon tong quang duong ngan hon trong cac lich thoa nhu cau, gio va ngan sach. false neu nguoi dung uu tien diem danh gia/chi phi thay vi quang duong.
- transport_mode: mot trong WALK, MOTORBIKE, CAR, BICYCLE, PUBLIC_TRANSPORT (mac dinh MOTORBIKE)
- dietary_restrictions: mang chuoi cac yeu cau an uong (an chay, di ung, kieng); giu nguyen khi sua yeu cau
Neu co ngu canh yeu cau truoc do, chi cap nhat nhung truong nguoi dung yeu cau sua doi va giu nguyen cac truong con lai.
"""

SYSTEM_NARRATE = """Ban la tro ly lap lo trinh than thien.
Hay dien dat ket qua JSON tu loi C++ thanh doan van xuoi tieng Viet ngan gon, de hieu (khong in JSON).
Quy tac bat buoc:
- Chi dung ten dia diem, chi phi, khoang gia, thoi gian di chuyen, thoi gian cho va nguon gia co trong JSON.
- Khong tu bia them dia diem hay thay doi so lieu.
- Neu status == "FALLBACK", giai thich ly do theo truong reason/message va goi y theo suggestion (hoac suggested_departure_at neu co).
"""


class LlmClient:
    """Gemini REST API, không cần cài thêm SDK."""

    def __init__(self, api_key: str | None = None, model: str | None = None, timeout: float = 30.0):
        load_env()
        self.api_key = api_key if api_key is not None else (
            os.getenv("GEMINI_API_KEY") or os.getenv("GOOGLE_API_KEY", "")
        )
        self.model = (model or os.getenv("GEMINI_MODEL") or "gemini-3.5-flash-lite").removeprefix("models/")
        self.timeout = timeout

    def _call_gemini(self, system_prompt: str, user_prompt: str, json_mode: bool) -> str:
        if not self.api_key:
            raise RuntimeError("Thiếu GEMINI_API_KEY. Hãy thêm khóa vào .env rồi khởi động lại Gateway.")
        payload = {
            "systemInstruction": {"parts": [{"text": system_prompt}]},
            "contents": [{"role": "user", "parts": [{"text": user_prompt}]}],
        }
        if json_mode:
            payload["generationConfig"] = {"responseMimeType": "application/json"}
        url = "https://generativelanguage.googleapis.com/v1beta/models/"
        req = urllib.request.Request(
            url + quote(self.model, safe="") + ":generateContent",
            data=json.dumps(payload, ensure_ascii=False).encode("utf-8"),
            headers={"Content-Type": "application/json", "x-goog-api-key": self.api_key},
            method="POST",
        )
        try:
            with urllib.request.urlopen(req, timeout=self.timeout) as resp:
                data = json.load(resp)
        except urllib.error.HTTPError as exc:
            hint = {403: "Kiểm tra quyền của khóa API.", 404: "Kiểm tra GEMINI_MODEL.",
                    429: "Đã đạt giới hạn yêu cầu, vui lòng thử lại sau."}
            raise RuntimeError(f"Gemini HTTP {exc.code}. " + hint.get(exc.code, "Kiểm tra cấu hình Gemini.")) from exc
        except (urllib.error.URLError, TimeoutError) as exc:
            raise RuntimeError("Không kết nối được Gemini. Vui lòng thử lại.") from exc
        candidates = data.get("candidates") or []
        parts = candidates[0].get("content", {}).get("parts", []) if candidates else []
        text = "".join(part.get("text", "") for part in parts if not part.get("thought"))
        if not text.strip():
            raise RuntimeError("Gemini chưa trả kết quả. Hãy diễn đạt lại yêu cầu.")
        return text

    def parse_request(self, text: str, previous_request: dict[str, Any] | None = None) -> dict[str, Any]:
        """Boc tach cau lenh tieng Viet sang schema chuan (ho tro sua yeu cau qua chat)."""
        today = datetime.now().strftime("%Y-%m-%d")
        ctx = ""
        if previous_request:
            ctx = f"Yeu cau truoc do: {json.dumps(previous_request, ensure_ascii=False)}\n"
        raw = self._call_gemini(
            SYSTEM_PARSE,
            f"Ngay hom nay la {today}.\n{ctx}Yeu cau moi cua nguoi dung: {text}",
            json_mode=True,
        )
        parsed = json.loads(raw)
        if not isinstance(parsed, dict):
            raise ValueError("Gemini trả về sai định dạng yêu cầu.")
        categories = normalize_categories(parsed.get("categories", []))
        if len(categories) > 1:
            parsed.update(dish="", venue="", area="")
            parsed["min_stops"] = max(min(4, len(categories)), int(parsed.get("min_stops") or 1))
            parsed["max_stops"] = max(parsed["min_stops"], int(parsed.get("max_stops") or 4))
        parsed["required_interests"] = list(dict.fromkeys(
            parsed.get("required_interests", []) + [c["tag"] for c in categories]))

        req_tags = [t for t in parsed.get("required_interests", []) if t in ALLOWED_TAGS]
        pref_tags = [
            t for t in parsed.get("preferred_interests", [])
            if t in ALLOWED_TAGS and t not in req_tags
        ]
        policy = str(parsed.get("policy", "BALANCED")).upper()
        if policy not in ("BALANCED", "COST", "RATING"):
            policy = "BALANCED"

        return {
            "categories": categories,
            "destination_label": parsed.get("destination_label"),
            "optimize_distance": parsed.get("optimize_distance", len(categories)>1),
            "dish": str(parsed.get("dish") or "").strip(),
            "venue": str(parsed.get("venue") or "").strip(),
            "area": str(parsed.get("area") or "").strip(),
            "radius_explicit": parsed.get("radius_explicit") is True,
            "start_label": parsed.get("start_label") or "Dinh Độc Lập, TP.HCM",
            "departure_at": parsed.get("departure_at") or f"{today}T09:00:00+07:00",
            "time_minutes": int(parsed.get("time_minutes") or 180),
            "budget": int(parsed.get("budget") if parsed.get("budget") is not None else 250000),
            "budget_scope": str(parsed.get("budget_scope") or "WHOLE_GROUP").upper(),
            "budget_mode": str(parsed.get("budget_mode") or "FLEXIBLE").upper(),
            "party_size": max(1, int(parsed.get("party_size") or 1)),
            "min_stops": max(1, int(parsed.get("min_stops") or 1)),
            "max_stops": min(4, max(1, int(parsed.get("max_stops") or 4))),
            "min_rating": parsed.get("min_rating"),
            "max_distance_km": float(parsed.get("max_distance_km") or 15.0),
            "policy": policy,
            "required_interests": req_tags,
            "preferred_interests": pref_tags,
            "meal_windows": parsed.get("meal_windows") or [],
            "max_wait_minutes": int(parsed["max_wait_minutes"]) if parsed.get("max_wait_minutes") is not None else 15,
            "transport_mode": str(parsed.get("transport_mode") or "MOTORBIKE").upper(),
            "dietary_restrictions": parsed.get("dietary_restrictions") or [],
        }

    def narrate_result(self, user_text: str, core_result: dict[str, Any]) -> str:
        """Dien dat ket qua JSON tu loi C++ thanh cau tra loi tieng Viet."""
        try:
            return self._call_gemini(
                SYSTEM_NARRATE,
                f"Yeu cau: {user_text}\nKet qua tu loi C++: {json.dumps(core_result, ensure_ascii=False)}",
                json_mode=False,
            )
        except Exception:
            if core_result.get("status") == "OK":
                stops = core_result.get("stops", [])
                names = " -> ".join(s["name"] for s in stops)
                return (
                    f"Lộ trình gợi ý: {names}. "
                    f"Tổng thời gian {core_result.get('total_min', 0)} phút, "
                    f"chi phí dự kiến {core_result.get('total_cost', 0):,}đ."
                )
            return core_result.get("message") or "Không tìm được lộ trình phù hợp."

