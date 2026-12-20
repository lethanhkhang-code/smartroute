"""Chuyen nhu cau tim rieng thanh rang buoc ID cho Core; khong xep hang tuyen o Gateway."""
import math

from .schema import distance_m


def required_groups(categories, places):
    return [[p["id"] for p in places if index in p.get("intent_ids", [])]
            for index in range(len(categories))]


def distance_edges(request, places, travel):
    nodes = [dict(id="START", lat=request["start_lat"], lng=request["start_lng"])] + places
    targets=places
    if request.get("destination"):
        end=dict(request["destination"],id="END")
        nodes.append(end)
        targets=places+[end]
    usable = [e for e in travel if e.get("status") == "OK"]
    road = bool(usable) and all(type(e.get("meters")) in (int, float)
                               and math.isfinite(e["meters"]) and e["meters"] >= 0 for e in usable)
    # Dung cung mot thuoc do cho ca luot tim, tranh so sanh km duong bo voi duong chim bay.
    if road:
        return [dict(**{"from": e["from"], "to": e["to"]}, meters=e["meters"]) for e in usable], "ROAD"
    return [dict(**{"from": a["id"], "to": b["id"]},
                 meters=round(distance_m(a["lat"],a["lng"],b["lat"],b["lng"])))
            for a in nodes for b in targets if a["id"] != b["id"]], "GEOGRAPHIC_ESTIMATE"


def assign_intents(stops, groups):
    """Gan nhan hien thi cho ket qua Core da kiem tra, moi diem toi da mot nhu cau."""
    assignments = {}
    def match(index):
        if index == len(groups):
            return True
        for stop in stops:
            pid = stop["id"]
            if pid in assignments or pid not in groups[index]:
                continue
            assignments[pid] = index
            if match(index+1):
                return True
            del assignments[pid]
        return False
    if not match(0):
        raise ValueError("Core route did not cover all distinct search intents")
    return assignments
