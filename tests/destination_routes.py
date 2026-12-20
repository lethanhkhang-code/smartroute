"""Diem den co dinh: tinh chang cuoi, gio den, luu/mo va toi uu S -> diem ghe -> END."""
import copy
import json
import os
import subprocess
import sys
import tempfile
from pathlib import Path

root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root))
core=Path(sys.argv[1]).resolve()
manual=core.with_name("manual_cli"+core.suffix)
end=dict(label="Destination",lat=10.8,lng=106.72)
trip=dict(title="Destination test",date="2026-12-20",start_label="Start",start_lat=10.77,start_lng=106.69,
          transport="WALK",departure=540,deadline=1080,max_wait_minutes=15,party_size=1,budget=None,destination=end)
with tempfile.TemporaryDirectory() as data:
    p=subprocess.Popen([str(manual),data],stdin=subprocess.PIPE,stdout=subprocess.PIPE)
    def send(op,expected=None,**params):
        p.stdin.write((json.dumps(dict(op=op,**params))+"\n").encode());p.stdin.flush()
        result=json.loads(p.stdout.readline())
        if expected:assert result.get("code",result["status"])==expected,result
        else:assert result["status"]!="ERROR",result
        return result
    try:
        state=send("draft.create",trip=trip,stops=[])
        assert state["draft"]["trip"]["destination"]==end and state["report"]["finish"] is None
        state=send("legs.upsert",manual=True,legs=[dict(**{"from":"START","to":"END"},status="OK",minutes=12)])
        state=send("session.state")
        assert state["report"]["verdict"]=="OK" and state["report"]["destination_arrival"]==552
        late=send("edit",action="SET_TRIP",trip=dict(trip,deadline=545))
        assert "LATE" in late["report"]["issues"]
        send("undo")
        changed=send("edit",action="SET_TRIP",trip=dict(trip,destination=dict(end,lat=10.81)))
        assert changed["report"]["destination_arrival"] is None
        send("undo")
        send("legs.upsert",manual=True,legs=[dict(**{"from":"START","to":"END"},status="OK",minutes=12)])
        state=send("session.state")
        send("draft.create","INVALID_INPUT",trip=dict(trip,destination=dict(end,lat=True)),stops=[],discard=True)
        assert send("session.state")["draft"]==state["draft"]
        send("draft.save","SAVED",confirmed=True,revision=state["revision"],draft_id=state["draft_id"])
        send("draft.close",discard=True)
        reopened=send("draft.open",draft_id=state["draft_id"])
        assert reopened["draft"]["trip"]["destination"]==end
        assert reopened["report"]["destination_arrival"]==552
    finally:p.stdin.close();p.wait(timeout=10)

if "--manual-only" in sys.argv:
    print("Manual destination persistence, arrival, limits and undo: PASS")
    sys.exit(0)

fixture=json.loads((root/"tests/fixtures/plan_ok_input.json").read_text(encoding="utf-8"))
request=dict(fixture["request"],destination=end,min_stops=1,max_stops=1,min_rating=None,policy="RATING",
             time_minutes=60,budget=1000000,budget_mode="FLEXIBLE",required_interests=["food"],preferred_interests=[],
             categories=[],meal_windows=[],optimize_distance=True)
places=[]
for pid in "AB":
    place=copy.deepcopy(fixture["places"][0]);place.update(id=pid,place_id=pid,name=pid,tags=["food"],rating=4.0,
             visit_minutes=10,hours_source="CURRENT",windows=[[0,1440]],lat=request["start_lat"],lng=request["start_lng"])
    places.append(place)
matrix=[dict(**{"from":a,"to":b},status="OK",minutes=t,meters=m) for a,b,t,m in
        [("START","A",1,1),("START","B",2,20),("A","END",10,1000),("B","END",2,20)]]
req=dict(request,distance_edges=[{k:e[k] for k in ("from","to","meters")} for e in matrix])
def plan(r,edges=matrix):
    result=subprocess.run([str(core),"plan","--provider=matrix"],input=json.dumps(dict(request=r,places=places,travel_minutes=edges)).encode(),capture_output=True)
    return json.loads(result.stdout)
result=plan(req)
assert result["status"]=="OK" and result["stops"][0]["id"]=="B",result
assert result["total_distance_meters"]==40 and result["total_min"]==14
assert result["destination"]["travel_minutes"]==2 and result["destination"]["arrival"]==result["stops"][-1]["finish"]+2
short=plan(dict(req,time_minutes=13))
assert short["status"]=="FALLBACK" and short["extra_minutes_needed"]==1
assert plan(req,[e for e in matrix if e["to"]!="END"])["status"]=="FALLBACK"
assert plan(dict(req,destination=None))["stops"][0]["id"]=="A"

with tempfile.TemporaryDirectory() as data:
    os.environ.update(CORE_EXE=str(core),MANUAL_EXE=str(manual),SR_CACHE=":memory:",SR_DRAFTS=data,
                      GOONG_API_KEY="",TOMTOM_API_KEY="",GEMINI_API_KEY="")
    from gateway import app
    app.HISTORY_FILE=Path(data)/"history.jsonl"
    g=app.SmartRouteGateway()
    try:
        route=g.plan(dict(request=request,places=places,travel_minutes=matrix,session_id="end-test"))[1]
        assert route["destination"]["name"]==end["label"] and route["total_distance_meters"]==40
        assert g.save(dict(session_id="end-test",plan_id=route["plan_id"],confirmed=True))[0]==200
        assert g.history()[1]["items"][0]["payload"]["destination"]["label"]==end["label"]
        draft=g.draft(dict(session_id="end-test",plan_id=route["plan_id"],confirmed=True))[1]
        state=app.manual.exchange(dict(op="session.state"))
        assert state["draft"]["trip"]["destination"]==end
        assert state["report"]["destination_arrival"]==route["destination"]["arrival"]
    finally:app.manual.close();g.browser.close();g.maps.cache.db.close();app.GATEWAY.maps.cache.db.close()
print("Destination routes: manual save/open/undo/invalidation, END-aware optimum, final-leg time limit, auto-to-manual import PASS")
