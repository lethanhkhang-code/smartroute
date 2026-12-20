"""[N1] gateway/core.py
Hop dong goi loi C++ (smartroute.exe):
- Tach rieng 2 lenh: plan va save.
- Kiem tra stdout dung 1 dong JSON hop le va doi chieu exit code.
- Tinh route_id = SHA-256(canonical_json(payload)) chi khi luu sau xac nhan.
"""

from __future__ import annotations

import hashlib
import json
import os
import subprocess
import unicodedata
from dataclasses import dataclass
from pathlib import Path
from typing import Any

from .schema import ROOT_N1, normalize_request, to_utc

EXIT_NAMES = {
    0: "OK",
    2: "INVALID_INPUT",
    3: "SEARCH_INTERRUPTED",
    4: "DATA_ERROR",
    5: "INTERNAL",
    6: "ID_CONFLICT",
    7: "SAVE_FAILED",
}


def find_core_exe() -> str:
    if os.getenv("CORE_EXE"):
        return os.environ["CORE_EXE"]
    suffix = ".exe" if os.name == "nt" else ""
    options = [
        ROOT_N1 / "build-destination" / ("smartroute" + suffix),
        ROOT_N1 / "build-ui-restore" / ("smartroute" + suffix),
        ROOT_N1 / "core" / "bin" / ("smartroute" + suffix),
        ROOT_N1 / "build" / ("smartroute" + suffix),
    ]
    return str(next((p for p in options if p.is_file()), options[0]))


@dataclass
class CoreResult:
    exit_code: int
    body: dict[str, Any]
    log: str


def _nfc(x: Any) -> Any:
    if isinstance(x, str):
        return unicodedata.normalize("NFC", x)
    if isinstance(x, float):
        raise ValueError("Payload luu khong duoc chua so thuc (float)")
    if isinstance(x, list):
        return [_nfc(v) for v in x]
    if isinstance(x, dict):
        return {_nfc(k): _nfc(v) for k, v in x.items()}
    return x


def canonical_json(payload: dict[str, Any]) -> str:
    return json.dumps(_nfc(payload), sort_keys=True, ensure_ascii=False, separators=(",", ":"), allow_nan=False)


def route_id(payload: dict[str, Any]) -> str:
    return hashlib.sha256(canonical_json(payload).encode("utf-8")).hexdigest()


def build_save_payload(plan_ok: dict[str, Any], request: dict[str, Any]) -> dict[str, Any]:
    """Dong goi payload v1 chi tu ket qua OK da tim vet can (exhaustive == True)."""
    if plan_ok.get("status") != "OK" or not plan_ok.get("exhaustive"):
        raise ValueError("Chi duoc luu lo trinh OK da tim kiem day du")
    req = normalize_request(request)
    if req["party_size"] != plan_ok["party_size"] or req["departure_at"] != plan_ok["departure_at"]:
        raise ValueError("Request va ket qua lo trinh khong khop")
    payload = {
        "v": 1,
        "vehicle": req.get("vehicle", "bike"),
        "departure_utc": to_utc(req["departure_at"]),
        "party_size": plan_ok["party_size"],
        "budget": req["budget"],
        "budget_mode": plan_ok["budget_mode"],
        "policy": plan_ok["policy"],
        "provider": plan_ok["provider"],
        "stops": [
            {k: s[k] for k in ("id", "travel_minutes", "wait_minutes", "start", "finish")}
            | {
                "meal": s["meal"] or "",
                "price": {k: s["price"][k] for k in ("min", "expected", "max", "source")},
            }
            for s in plan_ok["stops"]
        ],
        "total_min": plan_ok["total_min"],
        "total_cost": plan_ok["total_cost"],
        "budget_used": plan_ok["budget_used"],
    }
    if plan_ok.get("destination"):
        end=plan_ok["destination"]
        payload["destination"]={"label":end["name"],"lat_e6":round(end["lat"]*1000000),"lng_e6":round(end["lng"]*1000000),
                                "travel_minutes":end["travel_minutes"],"arrival":end["arrival"]}
    return payload


def _run_subprocess(args: list[str], stdin_obj: dict[str, Any], timeout: float) -> CoreResult:
    def make_error(code: int, msg: str) -> CoreResult:
        return CoreResult(code, {"status": "ERROR", "code": EXIT_NAMES[code], "message": msg}, "")

    exe = find_core_exe()
    try:
        raw_in = json.dumps(stdin_obj, ensure_ascii=False, allow_nan=False).encode("utf-8")
    except (TypeError, ValueError):
        return make_error(2, "JSON dau vao khong hop le")

    try:
        proc = subprocess.run(
            [exe, *args],
            input=raw_in,
            capture_output=True,
            cwd=str(ROOT_N1),
            timeout=timeout,
            check=False,
        )
    except subprocess.TimeoutExpired:
        return make_error(7 if args[0] == "save" else 3, "Qua thoi gian cho loi C++")
    except OSError:
        return make_error(5, f"Khong mo duoc file thuc thi C++: {exe}")

    try:
        out = proc.stdout.decode("utf-8").strip()
        body = json.loads(out)
        if not isinstance(body, dict) or "\n" in out or "\r" in out:
            raise ValueError("stdout phai la dung 1 dong JSON")
    except (UnicodeDecodeError, ValueError):
        return make_error(5, "Loi C++ tra ve stdout khong hop le")

    return CoreResult(proc.returncode, body, proc.stderr.decode("utf-8", "replace"))


def run_plan(
    core_input: dict[str, Any],
    provider: str = "matrix",
    prices_path: str | None = None,
    graph_dir: str | None = None,
    timeout: float = 10.0,
) -> CoreResult:
    """Lenh 1: Goi smartroute plan (khong ghi tep lich su)."""
    args = ["plan", f"--provider={provider}"]
    if graph_dir:
        args.append(f"--graph-dir={graph_dir}")
    if prices_path:
        args.append(f"--prices={prices_path}")
    return _run_subprocess(args, core_input, timeout)


def run_save(payload: dict[str, Any], history_path: str, timeout: float = 10.0) -> CoreResult:
    """Lenh 2: Goi smartroute save (chi goi sau khi nguoi dung xac nhan)."""
    canon = canonical_json(payload)
    rid = route_id(payload)
    return _run_subprocess(
        ["save", f"--history={history_path}"],
        {"route_id": rid, "payload_canonical": canon},
        timeout,
    )

