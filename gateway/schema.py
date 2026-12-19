"""[N1] gateway/schema.py
Chuan hoa bien moi truong (.env), chuan hoa ngan sach dung mot lan,
phan biet 'toi da 4 diem' (max_stops) voi 'toi da 250k' (budget),
chuan hoa ngay gio ISO-8601 (co qua dem) va chon truoc toi da 15 ung vien.
"""

from __future__ import annotations

import math
import os
from datetime import datetime, timezone
from pathlib import Path
from typing import Any

ROOT_N1 = Path(__file__).resolve().parents[1]


ALLOWED_TAGS = [
    "food", "cafe", "history", "culture",
    "nature", "shopping", "entertainment", "checkin",
]


def load_env() -> None:
    """Cau hinh rieng cua du an, uu tien bien moi truong."""
    env_path = ROOT_N1 / ".env"
    if not env_path.is_file():
        return
    for raw in env_path.read_text(encoding="utf-8-sig").splitlines():
        line = raw.strip()
        if not line or line.startswith("#") or "=" not in line:
            continue
        key, value = line.split("=", 1)
        key = key.strip()
        value = value.strip().strip('"').strip("'")
        if key and value:
            os.environ.setdefault(key, value)


def to_utc(iso_value: str) -> str:
    """Kiem tra chuoi ISO-8601 co mui gio va doi sang UTC."""
    dt = datetime.fromisoformat(iso_value)
    if dt.utcoffset() is None:
        raise ValueError("departure_at bat buoc phai co mui gio (vd +07:00)")
    return dt.astimezone(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


def normalize_time_windows(windows: list[list[int]] | None) -> list[list[int]]:
    """Chuan hoa ca mo cua/ca nghi (ho tro qua dem: close <= open -> +1440)."""
    if windows is None:
        return []
    out: list[list[int]] = []
    for pair in windows:
        if not isinstance(pair, (list, tuple)) or len(pair) != 2:
            raise ValueError("Moi ca mo cua phai co dang [open, close]")
        op, cl = int(pair[0]), int(pair[1])
        if cl <= op:
            cl += 1440  # Chuan hoa gio qua dem (vi du 22:00 -> 02:00 hom sau)
        if op < 0 or cl <= op or cl > 2880:
            raise ValueError("Ca mo cua khong hop le")
        out.append([op, cl])
    out.sort(key=lambda x: (x[0], x[1]))
    return out


def normalize_request(request: dict[str, Any]) -> dict[str, Any]:
    """Chuan hoa yeu cau dung MOT lan:
    - Chuan hoa ngan sach PER_PERSON -> WHOLE_GROUP (khong bao gio nhan doi).
    - Phan biet ro max_stops (1..4 diem) voi budget (VND >= 0).
    - Kiem tra departure_at, time_minutes, max_distance_km, policy.
    """
    out = dict(request)

    people = out.setdefault("party_size", 1)
    if type(people) is not int or not (1 <= people <= 2147483647):
        raise ValueError("party_size phai la so nguyen >= 1")

    amount = out.get("budget")
    if type(amount) is not int or amount < 0:
        raise ValueError("budget phai la so nguyen VND >= 0")

    scope = str(out.get("budget_scope", "WHOLE_GROUP")).upper()
    if scope == "PER_PERSON":
        amount *= people
    elif scope != "WHOLE_GROUP":
        raise ValueError("budget_scope phai la WHOLE_GROUP hoac PER_PERSON")
    if amount > 2**63 - 1:
        raise ValueError("budget vuot gioi han int64")

    # Sau khi chuan hoa, luon dat budget_scope = WHOLE_GROUP de tranh nhan lai lan 2
    out["budget"] = amount
    out["budget_scope"] = "WHOLE_GROUP"

    mode = str(out.get("budget_mode", "FLEXIBLE")).upper()
    if mode not in ("STRICT", "FLEXIBLE"):
        raise ValueError("budget_mode phai la STRICT hoac FLEXIBLE")
    out["budget_mode"] = mode

    # Phan biet ro: 'toi da 4 diem' -> max_stops (1..4), khong nham voi budget
    min_stops = int(out.get("min_stops", 1))
    max_stops = int(out.get("max_stops", 3))
    if not (1 <= min_stops <= max_stops <= 4):
        raise ValueError("So diem dung phai thoa 1 <= min_stops <= max_stops <= 4")
    out["min_stops"] = min_stops
    out["max_stops"] = max_stops

    time_min = int(out.get("time_minutes", 180))
    if not (15 <= time_min <= 1440):
        raise ValueError("time_minutes phai trong khoang 15..1440 phut")
    out["time_minutes"] = time_min

    out["max_distance_km"] = float(out.get("max_distance_km", 15.0))
    if out["max_distance_km"] <= 0:
        raise ValueError("max_distance_km phai > 0")

    policy = str(out.get("policy", "BALANCED")).upper()
    if policy not in ("BALANCED", "COST", "RATING"):
        raise ValueError("policy phai la BALANCED, COST hoac RATING")
    out["policy"] = policy

    req_tags = [t for t in out.get("required_interests", []) if t in ALLOWED_TAGS]
    pref_tags = [
        t for t in out.get("preferred_interests", [])
        if t in ALLOWED_TAGS and t not in req_tags
    ]
    out["required_interests"] = list(dict.fromkeys(req_tags))
    out["preferred_interests"] = list(dict.fromkeys(pref_tags))
    out["meal_windows"] = out.get("meal_windows") or []
    out["max_wait_minutes"] = int(out.get("max_wait_minutes", 15))

    to_utc(str(out["departure_at"]))
    return out


def distance_m(lat1: float, lng1: float, lat2: float, lng2: float) -> float:
    a, b = math.radians(lat1), math.radians(lat2)
    dl = math.radians(lng2 - lng1)
    h = math.sin((b - a) / 2) ** 2 + math.cos(a) * math.cos(b) * math.sin(dl / 2) ** 2
    return 12742017.6 * math.asin(math.sqrt(min(1.0, h)))


def select_candidates(request: dict[str, Any], places: list[dict[str, Any]]) -> list[dict[str, Any]]:
    """Chon truoc toi da 15 ung vien truoc khi goi ma tran thoi gian (uu tien bua an + tag bat buoc)."""
    meals = [m["tag"] for m in request.get("meal_windows", [])]
    needed = sorted(set(request.get("required_interests", [])))
    relevant = set(meals + needed + request.get("preferred_interests", []))
    ranked: dict[str, tuple[tuple[float, float, str], dict[str, Any]]] = {}

    for p in places:
        pid = p.get("id", "")
        if not pid or pid == "START":
            raise ValueError("ID dia diem khong hop le")
        d = distance_m(request["start_lat"], request["start_lng"], p["lat"], p["lng"])
        rating = p.get("rating")
        if d > request["max_distance_km"] * 1000.0:
            continue
        if relevant and relevant.isdisjoint(p.get("tags", [])):
            continue
        if request.get("min_rating") is not None and (rating is None or rating < request["min_rating"]):
            continue
        stars = max(0.05, (rating or 0.0) / 5.0)
        price = p.get("price")
        cost = 1.0 / (1.0 + price["expected"] / 50000.0) if price else 0.0
        pol = request["policy"].upper()
        score = {"COST": cost, "RATING": stars, "BALANCED": (stars + cost) / 2.0}[pol]
        ranked.setdefault(pid, ((-score, d, pid), p))

    pool = [p for _, p in sorted(ranked.values(), key=lambda pair: pair[0])]
    chosen: list[dict[str, Any]] = []
    for i, tag in enumerate(meals + needed):
        if i >= len(meals) and any(tag in p.get("tags", []) for p in chosen):
            continue
        for j, p in enumerate(pool):
            if tag in p.get("tags", []):
                chosen.append(pool.pop(j))
                break
    return (chosen + pool)[:15]

