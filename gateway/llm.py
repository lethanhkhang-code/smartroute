"""N1 - Phân tích yêu cầu và diễn đạt kết quả bằng Gemini."""

from __future__ import annotations

import json
import os
import re
import time
import urllib.request
import urllib.error
from urllib.parse import quote
from datetime import datetime, timedelta, timezone
from typing import Any

from .schema import ALLOWED_TAGS, load_env

VN_TZ = timezone(timedelta(hours=7))


def _extract_json(text: str) -> str:
    cleaned = str(text or "").strip()
    if cleaned.startswith("```"):
        cleaned = re.sub(r"^```(?:json)?\s*", "", cleaned, flags=re.I)
        cleaned = re.sub(r"\s*```$", "", cleaned)
    start = cleaned.find("{")
    end = cleaned.rfind("}")
    if start != -1 and end > start:
        return cleaned[start : end + 1]
    return cleaned


SYSTEM_PARSE = f"""Ban la bo phan tich yeu cau lap lo trinh di chuyen, an uong va vui choi trong pham vi TP. Ho Chi Minh (gom TP. Thu Duc va tat ca quan/huyen TP.HCM).
Hay tra ve DUNG MOT DOI TUONG JSON hop le (khong kem markdown) gom cac truong:
- intent: "new" cho lich moi, "edit" khi thay doi lich cu hoac tra loi cau hoi, "repeat" khi chi yeu cau xem lai. Voi edit chi tra cac truong thay doi. Dung chuoi rong de xoa ten quan, mon hay khu vuc cu. Neu doi mon an, khong xoa cac hoat dong khac.
- queries: object theo tag, gia tri la loai dia diem cu the bang tieng Viet, khong gom quan/huyen. VD entertainment: rap chieu phim, karaoke, bowling, bida; cafe: ca phe san vuon, rooftop, tra sua; food: quan an, com tam, pho, bun bo, buffet, lau, sushi, nuong; nature: cong vien, bo song; history: bao tang; checkin: pho di bo; culture: trien lam; shopping: trung tam thuong mai, cho dem. Viet co dau. Khong tu bia ten thuong hieu.
- targets: object theo tag chua ten dia diem dich danh, vi du "phố đi bộ Nguyễn Huệ" => {{"checkin":"Phố đi bộ Nguyễn Huệ"}}. Giu day du ten rieng, khong rut gon thanh loai. Khong dien venue cho diem khong phai quan an neu co nhieu hoat dong. TUYET DOI KHONG dat diem xuat phat (start_label) vao targets hay required_interests (VD "đi bộ từ Nhà thờ Đức Bà ghé Bảo tàng" thi Nhà thờ Đức Bà CHI la start_label, KHONG phai diem ghe checkin).
- areas: object theo tag, gia tri la ten quan/huyen/TP Thu Duc cua tung hoat dong neu duoc chi dinh (VD: "Quận 1", "Thủ Đức", "Bình Thạnh", "Gò Vấp"), khong lay diem xuat phat lam dich. cinema_area chi dung khi xem phim.
- replace_tags: mang cac tag can thay dia diem. keep_tags: mang cac tag muon giu co dinh. favorite_tags: cac so thich duoc nguoi dung yeu cau ghi nho trong phien. ask_time: true neu chi noi buoi (chieu nay, toi nay) thieu gio bat dau, false khi da ro (bao gom "bay gio", "hien tai", "17h", "5h chieu").
- Khi chua biet noi xuat phat, de start_label rong va hoi lai. Khong tu gan toa do. Khong tu chon hoat dong neu chi noi "di choi" chung chung khong neu bat ky hoat dong nao. Neu nguoi dung noi "chua biet di dau" NHUNG co neu hoat dong (VD "di an toi roi cafe", "uong tra sua"), van trich xuat day du cac hoat dong do.
- Mo rong ten viet tat truong dai hoc va dia danh TP.HCM vao start_label/targets:
  UTE / HCMUTE / SPKT -> "Đại học Sư phạm Kỹ thuật TP.HCM, 1 Võ Văn Ngân, Thủ Đức"
  BK / Bách Khoa -> "Đại học Bách Khoa TP.HCM, 268 Lý Thường Kiệt, Quận 10"
  KHTN -> "Đại học Khoa học Tự nhiên TP.HCM, 227 Nguyễn Văn Cừ, Quận 5"
  HUTECH -> "Đại học Công nghệ TP.HCM, 475A Điện Biên Phủ, Bình Thạnh"
  UEH -> "Đại học Kinh tế TP.HCM, 59C Nguyễn Đình Chiểu, Quận 3"
  SGU -> "Đại học Sài Gòn, 273 An Dương Vương, Quận 5"
  TDTU / TĐT -> "Đại học Tôn Đức Thắng, 19 Nguyễn Hữu Thọ, Quận 7"
  UIT -> "Đại học Công nghệ Thông tin, Thủ Đức"
  Q1..Q12 -> "Quận 1".."Quận 12", TĐ -> "Thủ Đức", BT -> "Bình Thạnh", GV -> "Gò Vấp", PN -> "Phú Nhuận", TB -> "Tân Bình".
- Tra sua, ca phe, sinh to va nuoc ep chi dung tag cafe va queries.cafe. Khong ghi do uong vao dish. Neu vua an vua uong thi dish chi ghi mon an.
- dish: ten mon an cu the, co dau, sua loi chinh ta ("bánh tránh" -> "bánh tráng"), hoac chuoi rong. Khong dien "quan an", "an toi", "an trua" hay "ca phe" chung chung vao dish.
- venue: ten rieng quan dich, khong kem mon va dia chi, hoac chuoi rong. area: duong/khu vuc cua quan dich, hoac chuoi rong. Khong lay dia chi dich lam diem xuat phat.
- Vi du "ăn bánh tránh trộn quán tôm tít chỗ đình phong phú" => dish="bánh tráng trộn", venue="Tôm Tít", area="Đình Phong Phú", required_interests=["food"]. Khi tim quan gan diem xuat phat hay quan khac, xoa venue va area, cap nhat dish theo tin moi. Khi doi chu de xoa ca ba. Khi chi sua gio/ngan sach, giu yeu cau cu.
- Neu chi tim mot quan/mon, min_stops=max_stops=1. "ngon" khong tu suy ra min_rating. Chi dat min_rating khi nguoi dung ghi ro so sao.
- cinema_area: khu vuc rap phim trong TP.HCM (VD "Quận 1", "Thủ Đức", "Bình Thạnh", "Gò Vấp"). Neu dang sua lich cu, giu truong nay khi nguoi dung khong doi quan cua rap. Tra "" khi bo rap, bo gioi han quan hoac lap lich moi.
- visit_order: thu tu cac tag bat buoc neu nguoi dung quy dinh thu tu (VD "di an roi xem phim" => ["food","entertainment"], "uong ca phe roi an toi" => ["cafe","food"]). Khi chi sua ngan sach, gio hoac doi quan an, giu thu tu cu. Khi bo yeu cau ve thu tu hoac lap lich moi khong neu thu tu, tra [].
- radius_explicit: true neu nguoi dung gioi han ban kinh bang so km, mac dinh false.
- start_label: ten dia diem xuat phat trong TP.HCM (de rong neu chua biet).
- departure_at: ISO-8601 co mui gio +07:00 (vi du "2026-12-20T17:00:00+07:00"). Chu y doi "5h chieu" -> 17:00, "7h toi" -> 19:00.
- time_minutes: tong so phut di (so nguyen 15..1440, tinh dung khoang thoi gian tu gio bat dau den gio ket thuc, VD 17h den 21h => 240, mac dinh 180).
- budget: ngan sach VND (so nguyen >= 0, vi du "toi da 250k" / "tam 300k" / "chi con 70k" -> 250000 / 300000 / 70000, mac dinh 300000).
- budget_scope: "WHOLE_GROUP" ("ca nhom 3 nguoi 300k", "tong 450k") hoac "PER_PERSON" ("moi nguoi 100k", "100k/nguoi") (mac dinh "WHOLE_GROUP").
- budget_mode: "FLEXIBLE" hoac "STRICT" (mac dinh "FLEXIBLE").
- party_size: so nguoi (so nguyen >= 1, VD "ru 2 dua ban" = 3 nguoi, "1 minh" = 1, mac dinh 1).
- min_stops: so diem dung toi thieu (mac dinh 1).
- max_stops: so diem dung toi da 1..4 (vi du "toi da 4 diem" -> 4, KHONG nham voi budget).
- min_rating: so thuc 0..5 hoac null.
- max_distance_km: ban kinh km trong TP.HCM (so thuc 1..30, mac dinh 15.0).
- policy: "BALANCED" | "COST" | "RATING" (mac dinh "BALANCED").
- required_interests: mang cac tag bat buoc trong {ALLOWED_TAGS}.
- preferred_interests: mang cac tag uu tien trong {ALLOWED_TAGS} (khong trung required_interests).
- Khi nguoi dung yeu cau A va B, dat ca hai vao required_interests. Chi dung preferred_interests khi noi ro la khong bat buoc.
- meal_windows: mang rong [] trong da so truong hop. CHI them khung bua an (VD {{"meal":"LUNCH","tag":"food","start":660,"end":840}}) khi nguoi dung yeu cau ro an dung khung gio bua (VD di tu sang som 8h va muon an trua 11h-13h). Neu gio xuat phat da gan gio an (VD 17h-19h an toi hoac 11h-12h an trua), DE RONG [] de tranh phai cho doi.
- max_wait_minutes: so phut cho toi da (mac dinh 15).
Neu co ngu canh yeu cau truoc do, chi cap nhat nhung truong nguoi dung yeu cau sua doi va giu nguyen cac truong con lai.
"""

SYSTEM_NARRATE = """Ban la tro ly lap lo trinh than thien.
Hay dien dat ket qua JSON tu loi C++ thanh doan van xuoi tieng Viet ngan gon, de hieu (khong in JSON).
Quy tac bat buoc:
- Chi dung ten dia diem, chi phi, khoang gia, thoi gian di chuyen, thoi gian cho va nguon gia co trong JSON.
- Khong tu bia them dia diem hay thay doi so lieu.
- Neu status == "FALLBACK", giai thich ly do theo truong reason/message va goi y theo suggestion (hoac suggested_departure_at neu co).
"""


class GeminiUnavailable(RuntimeError):
    """Gemini tu choi tam thoi sau khi da thu lai."""


class LlmClient:
    """Gemini REST API, không cần cài thêm SDK."""

    def __init__(self, api_key: str | None = None, model: str | None = None, timeout: float = 30.0):
        load_env()
        self.api_key = api_key if api_key is not None else (
            os.getenv("GEMINI_API_KEY") or os.getenv("GOOGLE_API_KEY", "")
        )
        self.model = (model or os.getenv("GEMINI_MODEL") or "gemini-3.5-flash-lite").removeprefix("models/")
        self.timeout = timeout
        self.haiku_key = os.getenv("ANTHROPIC_API_KEY", "").strip()
        self.haiku_model = os.getenv("ANTHROPIC_MODEL") or "claude-haiku-5-5"

    def _call_haiku(self, system_prompt, user_prompt, json_mode):
        if json_mode:
            system_prompt += "\nReturn only a valid JSON object without Markdown."
        payload = {
            "model": self.haiku_model,
            "max_tokens": 2048,
            "system": system_prompt,
            "messages": [{"role": "user", "content": user_prompt}],
        }
        request = urllib.request.Request(
            "https://api.anthropic.com/v1/messages",
            data=json.dumps(payload).encode("utf-8"),
            headers={"Content-Type": "application/json", "anthropic-version": "2023-06-01",
                     "x-api-key": self.haiku_key},
        )
        with urllib.request.urlopen(request, timeout=min(20, self.timeout)) as response:
            data = json.load(response)
        text = "".join(part["text"] for part in data["content"] if part["type"] == "text").strip()
        if not text or data.get("stop_reason") in ("max_tokens", "refusal"):
            raise ValueError("Haiku chưa trả đủ dữ liệu.")
        if json_mode:
            text = _extract_json(text)
            if not isinstance(json.loads(text), dict):
                raise ValueError("Haiku trả sai định dạng.")
        return text

    def _generate(self, system_prompt, user_prompt, json_mode):
        try:
            result = self._call_gemini(system_prompt, user_prompt, json_mode)
            if json_mode:
                result = _extract_json(result)
                if not isinstance(json.loads(result), dict):
                    raise ValueError("Gemini trả sai cấu trúc JSON.")
            return result
        except ValueError:
            if not self.haiku_key or not json_mode:
                raise
        except RuntimeError as error:
            # Chi chuyen dich vu khi loi tam thoi, khong bo qua loi quyen truy cap.
            cause = error.__cause__
            if isinstance(cause, urllib.error.HTTPError):
                temporary = cause.code in (429, 500, 502, 503, 504)
            else:
                temporary = isinstance(cause, (urllib.error.URLError, TimeoutError))
            if not self.haiku_key or not temporary:
                raise
        try:
            return self._call_haiku(system_prompt, user_prompt, json_mode)
        except (OSError, ValueError, KeyError, TypeError) as error:
            raise GeminiUnavailable("Cả Gemini và Haiku đều chưa phản hồi hợp lệ. Hãy thử lại sau.") from error


    def retry_queries(self, message, choices):
        if (not self.api_key and not self.haiku_key) or not choices:
            return {}
        prompt = (
            "Chọn một từ khóa tiếng Việt phù hợp nhất cho mỗi nhóm trong danh sách choices để tìm lại địa điểm tại TP.HCM. "
            "Chỉ dùng giá trị có trong danh sách choices. Trả về JSON dạng {tag: keyword}."
        )
        try:
            raw = self._generate(
                prompt,
                json.dumps({"message": message, "choices": choices}, ensure_ascii=False),
                True,
            )
            result = json.loads(_extract_json(raw))
        except (OSError, ValueError, KeyError, TypeError, RuntimeError):
            return {}
        if not isinstance(result, dict):
            return {}
        return {tag: query for tag, query in result.items() if query in choices.get(tag, [])}

    def rerank_places(
        self,
        query_text: str,
        candidates: list[dict[str, Any]],
        tag: str = "",
        max_keep: int = 8,
    ) -> list[dict[str, Any]]:
        """Dung AI loc rac/nham dau tieng Viet va xep hang ung vien co that tu TomTom/Goong.
        Tuyet doi khong bia dia diem, chi chon va sap xep cac id da co san.
        """
        if len(candidates) <= 1 or (not self.api_key and not self.haiku_key):
            return candidates
        compact = [
            {
                "id": str(i),
                "name": str(c.get("name") or c.get("label") or "")[:90],
                "address": str(c.get("address") or "")[:110],
                "types": c.get("types") or [],
            }
            for i, c in enumerate(candidates[:14])
        ]
        system = (
            "Ban la bo loc va xep hang dia diem tai TP.HCM. "
            "Nhan yeu cau nguoi dung va danh sach ung vien co that. "
            "Hay tra ve DUNG MOT DOI TUONG JSON dang {\"keep\": [\"0\", \"2\", ...]} gom danh sach id phu hop nhat theo thu tu uu tien giam dan:\n"
            "- LOAI BO cac ket qua nham dau tieng Viet (VD tim 'phố đi bộ' nhung ra 'phở bò', tim 'cơm' ra '.com', tim 'Huệ' ra 'Huế'), "
            "hoac khong dung loai hoat dong (VD tim rap phim ra truong hoc/ngan hang).\n"
            "- UU TIEN quan/dia diem co ten rieng ro rang, quen thuoc, dung mon/khu vuc hon cac ten chung chung nhu 'Quán Ăn', 'Cơm', 'Cà Phê'.\n"
            "- Chi dung cac id co trong danh sach dau vao. Neu tat ca deu hop le thi giu lai va sap xep tot nhat len dau."
        )
        user = json.dumps(
            {"query": query_text[:200], "tag": tag, "candidates": compact},
            ensure_ascii=False,
        )
        try:
            raw = self._generate(system, user, True)
            parsed = json.loads(_extract_json(raw))
            keep_ids = parsed.get("keep")
            if not isinstance(keep_ids, list) or not keep_ids:
                return candidates
            ordered: list[dict[str, Any]] = []
            used: set[int] = set()
            for item_id in keep_ids:
                try:
                    idx = int(item_id)
                except (TypeError, ValueError):
                    continue
                if 0 <= idx < len(candidates) and idx not in used:
                    used.add(idx)
                    ordered.append(candidates[idx])
                    if len(ordered) >= max_keep:
                        break
            return ordered if ordered else candidates
        except (OSError, ValueError, KeyError, TypeError, RuntimeError):
            return candidates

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
        retry_delays = (1,) if self.haiku_key else (1, 2)
        deadline = time.monotonic() + min(40.0, self.timeout + sum(retry_delays))
        if self.haiku_key:
            deadline = min(deadline, time.monotonic() + 12)
        for attempt in range(len(retry_delays) + 1):
            try:
                timeout = min(self.timeout, max(0.1, deadline - time.monotonic()))
                with urllib.request.urlopen(req, timeout=timeout) as resp:
                    data = json.load(resp)
                break
            except urllib.error.HTTPError as exc:
                if exc.code == 503:
                    if (attempt < len(retry_delays)
                            and time.monotonic() + retry_delays[attempt] < deadline):
                        exc.close()
                        time.sleep(retry_delays[attempt])
                        continue
                    raise GeminiUnavailable(
                        "Gemini tạm thời chưa sẵn sàng (503). SmartRoute đã thử kết nối lại. "
                        "Bạn có thể thử sau hoặc chọn Lịch mẫu."
                    ) from exc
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
        now_vn = datetime.now(VN_TZ)
        today = now_vn.strftime("%Y-%m-%d")
        now_hhmm = now_vn.strftime("%H:%M")
        ctx = ""
        if previous_request:
            context = {k:v for k,v in previous_request.items() if k not in ("start_place_id","start_lat","start_lng","replace_tags","intent")}
            ctx = f"Yeu cau truoc do: {json.dumps(context, ensure_ascii=False)}\n"
        raw = self._generate(
            SYSTEM_PARSE,
            f"Ngay gio hien tai tai TP.HCM (UTC+7): {today} {now_hhmm}.\n{ctx}Yeu cau moi cua nguoi dung: {text}",
            json_mode=True,
        )
        parsed = json.loads(_extract_json(raw))
        if not isinstance(parsed, dict):
            raise ValueError("Gemini trả về sai định dạng yêu cầu.")

        previous = previous_request or {}
        intent = parsed.get("intent", "edit" if previous else "new")
        if intent not in ("new","edit","repeat"):
            intent = "new"
        if previous and re.match(r"^(đổi|thay|giảm|tăng|giữ|bỏ|thêm|chuyển|doi|giam|tang|giu|bo|them|chuyen)\s",text.lower()):
            intent = "edit"
        changes = parsed
        if intent == "edit" and previous:
            parsed = dict(previous)
            parsed.update(changes)
            for field in ("queries","areas","targets"):
                values = dict(previous.get(field) or {})
                if isinstance(changes.get(field),dict):
                    values.update(changes[field])
                parsed[field] = values
            if changes.get("departure_at") and "ask_time" not in changes:
                parsed["ask_time"] = False
            if changes.get("dish") and changes["dish"] != previous.get("dish"):
                parsed["venue"] = changes.get("venue","")
                parsed["queries"]["food"] = changes["dish"]
        else:
            previous = {}
        def tags(value):
            if not isinstance(value,list):
                return []
            return list(dict.fromkeys(t for t in value if isinstance(t,str) and t in ALLOWED_TAGS))

        def mapping(field):
            values = parsed.get(field)
            if not isinstance(values,dict):
                return {}
            return {t:v.strip()[:90] for t,v in values.items() if t in ALLOWED_TAGS and isinstance(v,str) and v.strip()}

        parsed["required_interests"] = tags(parsed.get("required_interests"))
        parsed["preferred_interests"] = tags(parsed.get("preferred_interests"))
        req_tags = [t for t in parsed.get("required_interests", []) if t in ALLOWED_TAGS]
        pref_tags = [
            t for t in parsed.get("preferred_interests", [])
            if t in ALLOWED_TAGS and t not in req_tags
        ]
        policy = str(parsed.get("policy", "BALANCED")).upper()
        if policy not in ("BALANCED", "COST", "RATING"):
            policy = "BALANCED"

        cinema_area = str(parsed.get("cinema_area", previous.get("cinema_area", "")) or "")
        visit_order = parsed.get("visit_order", previous.get("visit_order", []))
        if not isinstance(visit_order, list) or not all(isinstance(tag, str) for tag in visit_order):
            visit_order = []
        if len(visit_order) != len(req_tags) or set(visit_order) != set(req_tags):
            visit_order = []
        if "entertainment" not in req_tags:
            cinema_area = ""

        if "max_stops" not in changes and ("required_interests" in changes or not previous):
            count = len(req_tags) + len(pref_tags)
            if count:
                parsed["max_stops"] = max(count, int(parsed.get("min_stops") or 1))
        dep_raw = str(parsed.get("departure_at") or f"{today}T09:00:00+07:00").strip()
        try:
            dep_dt = datetime.fromisoformat(dep_raw.replace("Z", "+00:00"))
            if dep_dt.tzinfo is None:
                dep_dt = dep_dt.replace(tzinfo=VN_TZ)
            dep_iso = dep_dt.astimezone(VN_TZ).isoformat()
        except ValueError:
            dep_iso = f"{today}T09:00:00+07:00"
        time_min = max(15, min(1440, int(parsed.get("time_minutes") or 180)))
        max_dist = float(parsed.get("max_distance_km") or 15.0) if parsed.get("radius_explicit") is True else 15.0
        max_dist = max(1.0, min(30.0, max_dist))
        return {
            "intent": intent,
            "queries": mapping("queries"),
            "areas": mapping("areas"),
            "targets": mapping("targets"),
            "replace_tags": tags(changes.get("replace_tags")),
            "keep_tags": tags(parsed.get("keep_tags")),
            "favorite_tags": tags(parsed.get("favorite_tags", (previous_request or {}).get("favorite_tags"))),
            "ask_time": parsed.get("ask_time") is True,
            "cinema_area": cinema_area,
            "visit_order": visit_order,
            "dish": str(parsed.get("dish") or "").strip(),
            "venue": str(parsed.get("venue") or "").strip(),
            "area": str(parsed.get("area") or "").strip(),
            "radius_explicit": parsed.get("radius_explicit") is True,
            "start_label": str(parsed.get("start_label") or "").strip(),
            "departure_at": dep_iso,
            "time_minutes": time_min,
            "budget": max(0, int(parsed.get("budget") if parsed.get("budget") is not None else 250000)),
            "budget_scope": str(parsed.get("budget_scope") or "WHOLE_GROUP").upper(),
            "budget_mode": str(parsed.get("budget_mode") or "FLEXIBLE").upper(),
            "party_size": max(1, int(parsed.get("party_size") or 1)),
            "min_stops": max(1, int(parsed.get("min_stops") or 1)),
            "max_stops": min(4, max(1, int(parsed.get("max_stops") or 4))),
            "min_rating": parsed.get("min_rating"),
            "max_distance_km": max_dist,
            "policy": policy,
            "required_interests": req_tags,
            "preferred_interests": pref_tags,
            "meal_windows": parsed.get("meal_windows") or [],
            "max_wait_minutes": int(parsed["max_wait_minutes"]) if parsed.get("max_wait_minutes") is not None else 15,
        }

    def narrate_result(self, user_text: str, core_result: dict[str, Any]) -> str:
        """Dien dat ket qua JSON tu loi C++ thanh cau tra loi tieng Viet."""
        try:
            return self._generate(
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

