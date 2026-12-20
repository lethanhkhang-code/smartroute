"""Phien H1 cuc bo. Chi Session C++ so huu Draft va lich su."""
import atexit
import json
import math
import os
import queue
import subprocess
import threading
from datetime import datetime, timedelta, timezone
from pathlib import Path

from .core import find_core_exe, build_save_payload, route_id
from .maps import HCMC_CENTER, _with_hcmc, in_hcmc
from .schema import ROOT_N1

VN_TZ = timezone(timedelta(hours=7))

lock = threading.RLock()
worker = None
stream = None
version = 0
MESSAGES = {
    "NOT_FOUND": "Không tìm thấy địa điểm hoặc lịch đã lưu.",
    "DATA_ERROR": "Không đọc được dữ liệu. Hãy kiểm tra thư mục lưu.",
    "SAVE_FAILED": "Chưa ghi được tệp. Bản cũ vẫn được giữ.",
    "ID_CONFLICT": "Mã hoặc phiên bản không khớp. Hãy kiểm tra lịch trước khi mở lại.",
    "INVALID_INPUT": "Kiểm tra dữ liệu, điểm trùng, số điểm và thay đổi chưa lưu.",
    "INTERNAL": "Không xử lý được yêu cầu. Vui lòng kiểm tra lại lịch.",
    "STALE": "Phiên đã thay đổi. Tải lại trang để xem lịch hiện tại.",
    "UNAVAILABLE": "Chưa cấu hình dịch vụ này. Bạn có thể nhập thủ công.",
    "LOST": "Mất kết nối với trình sửa. Phần chưa lưu có thể đã mất. Mở lại lịch đã lưu."
}


class ManualError(ValueError):
    def __init__(self, code):
        self.code = code
        super().__init__(MESSAGES.get(code, MESSAGES["INTERNAL"]))


def executable():
    core = Path(find_core_exe())
    return Path(os.getenv("MANUAL_EXE", core.with_name("manual_cli"+core.suffix))).resolve()


def receive(pipe, replies):
    try:
        for line in pipe:
            replies.put(line)
    finally:
        replies.put(None)


def close():
    global worker
    with lock:
        if worker is None:
            return
        worker.stdin.close()
        try:
            worker.wait(timeout=1)
        except subprocess.TimeoutExpired:
            worker.kill()
            worker.wait()
        worker.stdout.close()
        worker = None


atexit.register(close)


def exchange(command):
    global worker, stream, version
    raw = json.dumps(command, ensure_ascii=False, allow_nan=False).encode() + b"\n"
    try:
        if worker is None:
            directory = Path(os.getenv("SR_DRAFTS", ROOT_N1 / "core/data/manual")).resolve()
            worker = subprocess.Popen([str(executable()), str(directory)], cwd=ROOT_N1,
                                      stdin=subprocess.PIPE, stdout=subprocess.PIPE, bufsize=0)
            stream = queue.Queue()
            threading.Thread(target=receive, args=(worker.stdout, stream), daemon=True).start()
            if command["op"] != "catalog.load":
                exchange(dict(op="catalog.load", date=datetime.now(VN_TZ).date().isoformat()))
                exchange(dict(op="catalog.demo",places=json.loads((ROOT_N1/"tests/manual/catalog.json").read_bytes())))
        if worker.poll() is not None:
            raise BrokenPipeError()
        # Gioi han ca ghi va doc. Ket thuc CLI neu pipe bi treo.
        watchdog = threading.Timer(12, worker.kill)
        watchdog.daemon = True
        watchdog.start()
        try:
            remaining = memoryview(raw)
            while remaining:
                count = worker.stdin.write(remaining)
                if not count:
                    raise BrokenPipeError()
                remaining = remaining[count:]
            worker.stdin.flush()
            line = stream.get(timeout=13)
        finally:
            watchdog.cancel()
        if not line:
            raise BrokenPipeError()
        result = json.loads(line)
    except (OSError, queue.Empty, json.JSONDecodeError, UnicodeError):
        version += 1
        close()
        raise ManualError("LOST")
    if result.get("status") == "ERROR":
        raise ManualError(result["code"])
    return result


def run_commands(commands):
    with lock:
        return [exchange(q) for q in commands]


def import_plan(route, request, places, edges, data):
    start = datetime.fromisoformat(request["departure_at"])
    departure = start.hour * 60 + start.minute
    if departure + route["total_min"] > 1440:
        raise ValueError("Lịch vượt quá ngày.")
    trip = dict(title=data.get("title") or request["start_label"], date=start.date().isoformat(),
                start_label=request["start_label"], start_lat=request["start_lat"],
                start_lng=request["start_lng"], departure=departure,
                transport={"bike":"MOTORBIKE","car":"CAR","walk":"WALK"}[request.get("vehicle","bike")],
                deadline=min(1440, departure + request["time_minutes"]),
                max_wait_minutes=request.get("max_wait_minutes",15),
                party_size=request["party_size"], budget=request["budget"])
    if request.get("destination"): trip["destination"]=request["destination"]
    stops, legs, originals = [], [], []
    previous = "START"
    for s in route["stops"]:
        pid = s["id"]
        stops.append(dict(id=pid, visit_minutes=s["visit_minutes"], meal=s.get("meal") or ""))
        legs.append(dict(to=pid, minutes=s["travel_minutes"], status="OK", **{"from":previous}))
        place = places[pid].copy()
        if s.get("price"):
            place["price"] = s["price"]
        originals.append(place)
        previous = pid
    if route.get("destination"):
        legs.append(dict(to="END",minutes=route["destination"]["travel_minutes"],status="OK",**{"from":previous}))
    chosen = {s["id"] for s in stops}
    candidates = [place for pid,place in places.items() if pid not in chosen]
    source = route_id(build_save_payload(route, request))
    # Giu nguyen gio mo cua. Khung bua chi la thong tin doi chieu.
    origin = dict(plan_id=route["plan_id"], meal_windows=request.get("meal_windows",[]), total_min=route["total_min"],
                  departure=departure, policy=request.get("policy"), demo=route.get("demo",False))
    return dict(op="draft.import", confirmed=True, plan_id=route["plan_id"], trip=trip,
                source_route_id=source, stops=stops, legs=legs, places=originals, origin=origin, candidates=candidates,
                discard=data.get("discard",False))


def preview(route, request, places, edges, data):
    # Tuong thich API cu. Web moi luon gui tung lenh vao /manual.
    global version
    with lock:
        version += 1
        cmd = import_plan(route, request, places, edges, data)
        state = exchange({"op":"session.state"})
        if state.get("source_route_id") != cmd["source_route_id"]:
            state = run_commands([cmd])[0]
        edits = data.get("edits", [])
        if not isinstance(edits,list) or len(edits)>100:
            raise ManualError("INVALID_INPUT")
        done = 0
        try:
            for edit in edits:
                state = exchange(dict(edit,op="edit"))
                done += int(state["changed"])
            # /draft cu tra moc ket thuc ke hoach H2 neu chua sua.
            # /manual va manual_report luon tra dung bao cao cua H1.
            report = dict(state["report"],manual_report=state["report"])
            report["planned_finish"]=cmd["trip"]["departure"]+route["total_min"]
            if not edits and not state.get("can_undo"):
                report["finish"]=report["planned_finish"]
            if data.get("confirmed") is True:
                state = exchange(dict(op="draft.save",revision=state["revision"],confirmed=True))
                done = 0
                report.update(draft_id=state["draft_id"],revision=state["revision"],status=state["status"])
            return report
        finally:
            for _ in range(done):
                exchange(dict(op="undo"))


def lookup(maps, text, bias=None):
    try:
        lat, lng = bias or HCMC_CENTER
        hits = maps.suggest(text, lat, lng)
        if hits:
            return {"provider":"goong", "items":[dict(p, label=p["name"]) for p in hits]}
    except (OSError, RuntimeError, ValueError):
        pass
    goong_ok = False
    if maps.api_key:
        try:
            data = maps._get_json("/v2/geocode", {"address": _with_hcmc(text)})
            for item in data.get("results") or []:
                loc = item.get("geometry", {}).get("location", {})
                if "lat" not in loc or "lng" not in loc:
                    continue
                lat, lng = float(loc["lat"]), float(loc["lng"])
                if not in_hcmc(lat, lng):
                    continue
                point = {
                    "place_id": item.get("place_id", ""),
                    "label": item.get("formatted_address") or item.get("name") or text,
                    "lat": lat,
                    "lng": lng,
                }
                return {"provider": "goong", "items": [point]}
            goong_ok = True
        except (OSError, RuntimeError, ValueError, KeyError, TypeError, AttributeError):
            pass
    eff_bias = bias if (bias and in_hcmc(bias[0], bias[1])) else HCMC_CENTER
    items = maps.tomtom_search(text, eff_bias)
    if items:
        return {"provider": "tomtom", "items": items}
    if items is not None:
        return {"provider": "tomtom", "items": items}
    if goong_ok:
        return {"provider": "goong", "items": []}
    return None


def travel(maps, trip, a, b, demo):
    if demo:
        return 8 + sum(map(ord,a["id"]+b["id"])) % 12
    vehicle = {"MOTORBIKE": "bike", "CAR": "car", "WALK": "walk"}[trip["transport"]]
    mode = {"bike": "motorcycle", "car": "car", "walk": "pedestrian"}[vehicle]
    points = [(a["lat"], a["lng"]), (b["lat"], b["lng"])]
    # Uu tien TomTom Routing truoc de tiet kiem quota Goong, fallback Goong neu can.
    if os.getenv("TOMTOM_API_KEY", "").strip():
        result = maps.tomtom_minutes(points, mode)
        if result is not None:
            return result
    goong_status = None
    if vehicle != "walk" and maps.api_key:
        try:
            row = maps._get_json("/v2/distancematrix", {
                "origins": f"{a['lat']},{a['lng']}", "destinations": f"{b['lat']},{b['lng']}",
                "vehicle": vehicle})["rows"][0]["elements"][0]
            if row.get("status") == "ZERO_RESULTS":
                goong_status = "NO_ROUTE"
            if row.get("status") == "OK":
                seconds = row["duration"]["value"]
                if type(seconds) in (float, int) and 0 <= seconds <= 86400:
                    return math.ceil(seconds / 60)
        except (OSError, RuntimeError, ValueError, KeyError, IndexError, TypeError):
            pass
    return goong_status


def fill(maps, draft, alternatives=None, index=None, demo=False, imported=False):
    trip = draft["trip"]
    nodes = {"START":dict(id="START",lat=trip["start_lat"],lng=trip["start_lng"])}
    stops = draft["stops"]
    pairs = []
    prev = "START"
    for s in stops:
        if s.get("place"):
            nodes[s["id"]] = s["place"]
        pairs.append([prev,s["id"]])
        prev = s["id"]
    if trip.get("destination"):
        nodes["END"]=dict(trip["destination"],id="END")
        pairs.append([prev,"END"])
    for option in alternatives or []:
        pid = option["id"]
        nodes[pid] = option["place"]
        pairs.append([stops[index-1]["id"] if index else "START",pid])
        if index+1<len(stops):
            pairs.append([pid,stops[index+1]["id"]])
        elif trip.get("destination"):
            pairs.append([pid,"END"])
    missing = exchange(dict(op="legs.missing",pairs=pairs))["pairs"]
    rows = []
    # Chi nap cac chang thieu sau khi chinh ban sao H2. Giu so phut tu nhap.
    imported_times = {}
    if imported and not demo and missing and trip["transport"] in ("WALK","CAR"):
        vehicle = "walk" if trip["transport"]=="WALK" else "car"
        needed = {pid for pair in missing for pid in pair}
        points = [node for key,node in nodes.items() if key in needed]
        if 2 <= len(points) <= 13:
            for edge in maps.tomtom_matrix(points, vehicle, None):
                if edge["status"]=="OK":
                    imported_times[edge["from"],edge["to"]] = edge["minutes"]
                else:
                    imported_times[edge["from"],edge["to"]] = "NO_ROUTE"
    for a,b in missing:
        if a not in nodes or b not in nodes:
            continue
        minutes = imported_times.get((a,b))
        if minutes is None:
            minutes = travel(maps,trip,nodes[a],nodes[b],demo)
        if imported and not demo and isinstance(minutes,int):
            minutes += {"WALK":0,"CAR":7,"MOTORBIKE":4}[trip["transport"]]
        if minutes is None:
            continue
        row = {"from":a,"to":b,"status":"NO_ROUTE"}
        if minutes != "NO_ROUTE":
            row.update(status="OK",minutes=minutes)
        rows.append(row)
    if rows:
        exchange(dict(op="legs.upsert",legs=rows))
    return bool(rows)


def dispatch(gateway, data):
    global version
    with lock:
        op = data["op"]
        if op not in {"session.state","draft.create","draft.import","draft.open","draft.list","draft.save",
                      "draft.close","draft.copy","draft.rename","draft.remove","place.range","place.top",
                      "place.get","place.add","place.update","place.remove","edit","undo","redo","check",
                      "legs.upsert","legs.missing","legs.clear","alternatives"}:
            raise ManualError("INVALID_INPUT")
        if op!="session.state" and data.get("version",version)!=version:
            # Mat phan hoi sau khi ghi. Chi thu lai dung ban vua luu.
            if op!="draft.save" or data.get("version")!=version-1:
                raise ManualError("STALE")
            current=exchange({"op":"session.state"})
            if (not current.get("active") or current["dirty"] or
                data.get("draft_id")!=current["draft_id"] or
                data.get("revision")!=current["revision"]-1):
                raise ManualError("STALE")
        if op=="draft.import":
            key = (data.get("session_id"),data.get("plan_id"))
            if key not in gateway.plans:
                raise ManualError("NOT_FOUND")
            data = import_plan(*gateway.plans[key],data)
        if op=="draft.create":
            data=dict(data,origin={"demo":data.get("demo") is True})
        if op in ("draft.create","draft.import","draft.open"):
            current=exchange({"op":"session.state"})
            if current.get("dirty") and data.get("discard") is not True:
                raise ManualError("INVALID_INPUT")
        result=exchange(data)
        if op=="alternatives":
            state=exchange(dict(op="session.state"))
            if fill(gateway.maps,state["draft"],result["options"],data["index"],state.get("origin",{}).get("demo"),imported=bool(state.get("source_route_id"))):
                result=exchange(data)
        elif op not in ("place.range","place.top","place.get","draft.list","legs.missing","check"):
            if op!="session.state":
                version+=1
            state=exchange(dict(op="session.state"))
            if state.get("active") and op not in ("draft.save","draft.rename","draft.copy","draft.remove","legs.clear"):
                if fill(gateway.maps,state["draft"],demo=state.get("origin",{}).get("demo"),imported=bool(state.get("source_route_id"))):
                    state=exchange(dict(op="session.state"))
            if op not in ("draft.rename","draft.copy","draft.remove"):
                result=dict(state,status=result["status"])
        result["version"]=version
        return result
