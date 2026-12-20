"""Doi chieu Core voi vet can: hai mon cung tag, hai diem rieng, tong km ngan nhat."""
import copy
import itertools
import json
import os
import random
import subprocess
import sys
from pathlib import Path
from unittest.mock import patch

root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root))
os.environ.update(CORE_EXE=str(Path(sys.argv[1]).resolve()), SR_CACHE=":memory:",
                  GOONG_API_KEY="", GEMINI_API_KEY="", TOMTOM_API_KEY="")
from gateway.intent_routes import distance_edges
from gateway.app import SmartRouteGateway

fixture=json.loads((root/"tests/fixtures/plan_ok_input.json").read_text(encoding="utf-8"))
request=dict(fixture["request"],min_stops=2,max_stops=2,time_minutes=600,budget=10000000,
             min_rating=None,policy="RATING",
             budget_mode="FLEXIBLE",required_interests=["food"],preferred_interests=[],meal_windows=[],
             categories=[dict(tag="food",dish="phở"),dict(tag="food",dish="mì cay")])
places=[]
for i,pid in enumerate("ABCD"):
    p=copy.deepcopy(fixture["places"][0])
    p.update(id=pid,place_id=pid,name=pid,tags=["food"],rating=5.0 if pid in "AC" else 1.0,
             intent_ids=[0] if pid in "AB" else [1],visit_minutes=10,
             hours_source="CURRENT",windows=[[0,1440]],lat=request["start_lat"],lng=request["start_lng"])
    places.append(p)
distances={(a,b):10000 for a in ["START",*"ABCD"] for b in "ABCD" if a!=b}
distances.update({("START","B"):100,("B","D"):100,("START","D"):90,("D","B"):90})
travel=[dict(**{"from":a,"to":b},status="OK",minutes=1,meters=m) for (a,b),m in distances.items()]
core_request=dict(request,optimize_distance=True,required_place_groups=[["A","B"],["C","D"]],
                  distance_edges=[dict(**{"from":a,"to":b},meters=m) for (a,b),m in distances.items()])
def run(req):
    process=subprocess.run([os.environ["CORE_EXE"],"plan","--provider=matrix"],
        input=json.dumps(dict(request=req,places=places,travel_minutes=travel)).encode(),capture_output=True,check=False)
    return json.loads(process.stdout)

best=run(core_request)
oracle=min((distances["START",a]+distances[a,b],(a,b)) for a,b in itertools.permutations("ABCD",2)
           if (a in "AB")!=(b in "AB"))
assert best["status"]=="OK" and best["exhaustive"]
assert best["total_distance_meters"]==oracle[0]==180
assert tuple(s["id"] for s in best["stops"])==oracle[1]==("D","B")
score_first=run(dict(core_request,optimize_distance=False))
assert {s["id"] for s in score_first["stops"]}=={"A","C"}
rng=random.Random(2026)
for trial in range(12):
    maximum=2+trial%3
    weights={edge:rng.randrange(0,1000) for edge in distances}
    matrix=[dict(**{"from":a,"to":b},meters=value) for (a,b),value in weights.items()]
    result=run(dict(core_request,max_stops=maximum,distance_edges=matrix))
    routes=(route for n in range(2,maximum+1) for route in itertools.permutations("ABCD",n)
            if any(p in "AB" for p in route) and any(p in "CD" for p in route))
    expected=min(sum(weights[a,b] for a,b in zip(("START",*route),route)) for route in routes)
    assert result["status"]=="OK" and result["total_distance_meters"]==expected,(trial,result,expected)
assert run(dict(core_request,required_place_groups=[["A"],["A"]]))["status"]=="FALLBACK"
assert run(dict(core_request,required_place_groups=[[]]))["status"]=="ERROR"
assert run(dict(core_request,distance_edges=[dict(**{"from":"START","to":"A"},meters=-1)]))["status"]=="ERROR"

gateway=SmartRouteGateway()
try:
    response=gateway.plan(dict(request=request,places=places,travel_minutes=travel))[1]
    assert response["status"]=="OK",response
    assert response["distance_basis"]=="ROAD" and response["total_distance_meters"]==180
    assert {s["intent_index"] for s in response["stops"]}=={0,1}
    missing=gateway.plan(dict(request=request,places=places[:2],travel_minutes=travel))[1]
    assert missing["reason"]=="MISSING_REQUIRED_PLACE" and len(missing["missing_intents"])==1
    partial=[dict(e) for e in travel];partial[0].pop("meters")
    meters,basis=distance_edges(request,places,partial)
    assert basis=="GEOGRAPHIC_ESTIMATE" and all(e["meters"]==0 for e in meters)
finally:
    gateway.browser.close();gateway.maps.cache.db.close()
print("Multi-intent Core/Gateway: distinct coverage, brute-force shortest route, missing group, invalid matrix PASS")
