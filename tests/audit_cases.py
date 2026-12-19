"""Regression R1, MC2 va thay the sau create/import. Chay voi manual_cli."""
from pathlib import Path
import json, subprocess, sys, tempfile
demo=[json.loads(x) for x in (Path(__file__).parent/"manual/demo.jsonl").read_bytes().splitlines()]
trip=dict(demo[5]["trip"],departure=480,deadline=1300,budget=5000000)
def point(i):
    return dict(demo[1]["places"][0],id=i,name=i,windows=[[0,1440]],visit_minutes=10)
def leg(a,b,n):
    return {"from":a,"to":b,"minutes":n,"status":"OK"}
def start():
    return subprocess.Popen([sys.argv[1],folder],stdin=subprocess.PIPE,stdout=subprocess.PIPE)
def close():
    child.stdin.close()
    assert child.wait(timeout=5)==0
def send(op,error=None,**args):
    child.stdin.write(json.dumps(dict(args,op=op)).encode()+b"\n")
    child.stdin.flush()
    r=json.loads(child.stdout.readline())
    assert r.get("code")==error,(op,error,r)
    return r
with tempfile.TemporaryDirectory(prefix="kiem-dinh-") as folder:
    child=start()
    send("catalog.load",date=trip["date"])
    def region(lat):
        return send("place.range",bounds=[lat,106.698,lat,106.698])["ids"]
    assert region(10.772)==[]
    for i in "ABC":
        send("place.add",place=point(i))
    assert region(10.772)==list("ABC")
    assert send("place.get",id="A")["place"]["lat"]==10.772
    tmp=Path(folder)/"places.jsonl.tmp"
    tmp.mkdir()
    moved=dict(point("A"),lat=11)
    send("place.update","DATA_ERROR",id="A",place=moved)
    assert region(10.772)==list("ABC") and not region(11)
    tmp.rmdir()
    send("place.update",id="A",place=moved)
    assert send("place.get",id="A")["place"]["lat"]==11
    assert region(11)==["A"] and region(10.772)==["B","C"]
    send("place.remove",id="A",confirmed=True)
    send("place.add","INVALID_INPUT",place=point("A"))
    close()
    child=start()
    send("catalog.load",date=trip["date"])
    send("place.add","INVALID_INPUT",place=point("A"))
    send("place.get","NOT_FOUND",id="A")
    assert not region(11) and region(10.772)==["B","C"]
    close()
    print("PASS R1 duplicate coordinates boundary write failure retirement restart")
with tempfile.TemporaryDirectory() as folder:
    child=start()
    candidates=[point(i) for i in "ABCDXYZ"]
    candidates[5].update(price=None,rating=None)
    candidates[6].update(windows=[])
    send("catalog.session",places=[dict(point("Q"),hours_source="UNKNOWN",windows=None)],date=trip["date"])
    assert send("place.get",id="Q")["place"]["hours_source"]=="UNKNOWN"
    send("catalog.session",places=candidates,date=trip["date"])
    query=dict(bounds=[10,106,11,107],tag="food")
    for order in ["PRICE_ASC","RATING_DESC"]:
        def rank(p):
            value=p["price"] if order=="PRICE_ASC" else p["rating"]
            score=0 if value is None else (value["expected"] if order=="PRICE_ASC" else -value)
            return value is None,score,p["id"]
        ref=[p["id"] for p in sorted(candidates,key=rank)]
        for k in [1,5,10,0,11]:
            r=send("place.top",None if 1<=k<=10 else "INVALID_INPUT",rank=order,k=k,**query)
            if 1<=k<=10:
                assert r["ids"]==ref[:k]
    for op in ["draft.create","draft.import"]:
        for ids,index in [("ABCD",0),("ABCD",1),("ABCD",3),("A",0)]:
            steps=[dict(id=i,visit_minutes=10,estimate=None,meal="") for i in ids]
            edges=[leg(a,b,1) for a,b in zip(["START",*ids],ids)]
            extra={}
            if op=="draft.import":
                extra=dict(plan_id="demo",source_route_id="route",places=[point(i) for i in ids],legs=edges,confirmed=True)
            send(op,trip=trip,stops=steps,discard=True,**extra)
            before="START" if not index else ids[index-1]
            edges.append(leg(before,"X",7))
            if before!="START":
                edges.append(leg("X",before,33))
            if index+1<len(ids):
                edges.extend([leg("X",ids[index+1],9),leg(ids[index+1],"X",44)])
            for other in "YZ":
                edges.append(leg(before,other,1))
            send("legs.load",legs=edges)
            original=send("session.state")
            previews=send("alternatives",index=index,mode="TOP",rank="RATING_DESC",order="RATING_DESC",k=10,**query)
            options={x["id"]:x["preview"] for x in previews["options"]}
            assert set(options)==set("ABCDXYZ")-set(ids) and send("session.state")==original
            assert "CLOSED" in options["Z"]["issues"] and options["Y"]["unknown_count"]==1
            expected=options["X"]
            assert expected["known_cost"]==100000*len(ids)
            assert expected["finish"]==480+11*len(ids)+6+(8 if index+1<len(ids) else 0)
            if index==1:
                assert [r["arrival"] for r in expected["rows"]]==[481,498,517,528]
            changed=send("edit",action="REPLACE",index=index,stop=dict(steps[index],id="X"))
            assert changed["report"]==expected
            assert send("undo")["draft"]==original["draft"]
            assert send("redo")["draft"]==changed["draft"]
    close()
    print("PASS heap vs sort and eight directed replacements")
