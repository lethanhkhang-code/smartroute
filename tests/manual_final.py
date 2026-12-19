"""Hop dong JSONL va bat bien cua phien C++."""
import tempfile, subprocess, json, sys
from pathlib import Path
demo = [json.loads(row) for row in (Path(__file__).parent/"manual/demo.jsonl").read_bytes().splitlines()]
trip = demo[5]["trip"]
def start():
    return subprocess.Popen([sys.argv[1], directory], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
def send(op, expect="OK", **data):
    p.stdin.write(json.dumps(dict(data,op=op)).encode()+b"\n")
    p.stdin.flush()
    row=json.loads(p.stdout.readline())
    assert row.get("code",row["status"])==expect,(op,row)
    return row
def stop():
    p.stdin.close()
    assert p.wait(timeout=5)==0
def point(i):
    return dict(id="X"+str(i),visit_minutes=10,estimate=None,meal="")
def edit(action,index=0,**data):
    return send("edit",action=action,index=index,**data)
with tempfile.TemporaryDirectory(prefix="lịch-") as directory:
    p=start()
    places=[dict(demo[1]["places"][0],id=point(i)["id"],windows=[[0,1400]]) for i in range(22)]
    places[1]["price"]=demo[1]["places"][1]["price"]
    places[2]["price"]=None
    places[3]["windows"]=[]
    places[4]["windows"]=[[700,810]]
    send("catalog.import",date=trip["date"],places=places,confirmed=True)
    created=send("draft.create",trip=trip,stops=[])
    assert not created["draft"]["stops"]
    for i in range(3):
        a=edit("ADD",i,stop=point(i))
    assert "MISSING_TRAVEL" in a["report"]["issues"]
    assert a["report"]["known_cost"]==100000 and a["report"]["unknown_count"]==1
    pairs=[["START","X0"],["X0","X1"],["X1","X2"]]
    legs=[{"from":x,"to":y,"minutes":4,"status":"OK"} for x,y in pairs]
    send("legs.load",legs=legs)
    assert send("check")["finish"]==682
    # R1. Doi ten giu chang. Doi toa do chi vo hieu hoa cac canh lien quan.
    place=dict(places[0],name="Ten moi")
    send("place.update",id="X0",place=place)
    assert not send("legs.missing",pairs=pairs)["pairs"]
    moved=dict(place,lat=10.9)
    send("place.update",id="X0",place=moved)
    assert send("legs.missing",pairs=pairs)["pairs"]==pairs[:2]
    assert send("place.get",id="X0")["place"]["lat"]==10.9
    assert send("place.range",bounds=[10.89,106,10.91,107])["ids"]==["X0"]
    assert "X0" not in send("place.range",bounds=[10.7,106,10.8,107],text="ten moi")["ids"]
    send("place.add","INVALID_INPUT",place=place)
    send("place.update","INVALID_INPUT",id="X0",place=dict(place,lat=99))
    assert send("place.range",bounds=[10.89,106,10.91,107])["ids"]==["X0"]
    send("place.remove",id="X21",confirmed=True)
    send("place.add","INVALID_INPUT",place=places[21])
    send("place.get","NOT_FOUND",id="X21")
    send("legs.load",legs=legs)
    send("legs.upsert",legs=[{"from":x,"to":"X3","minutes":4,"status":"OK"} for x,_ in pairs]+[{"from":"START","to":"X4","minutes":4,"status":"OK"}])
    for i in range(3):
        changed=edit("REPLACE",i,stop=point(3))
        assert "CLOSED" in changed["report"]["issues"]
        send("undo")
    assert any("WAIT" in code for code in edit("REPLACE",stop=point(4))["report"]["issues"])
    send("undo")
    send("legs.upsert",legs=[{"from":"START","to":"X0","status":"NO_ROUTE"}])
    assert "NO_ROUTE" in send("check")["issues"]
    send("legs.load",legs=legs)
    edit("SET_PRICE",2,estimate=80000)
    assert send("check")["cost"]==260000
    send("undo")
    edit("SET_VISIT",visit_minutes=10)
    for v in [True,None,12.75,2**70,"5",-1,{}]:
        edit("SET_VISIT",visit_minutes=v,expect="INVALID_INPUT")
        edit("REMOVE",index=v,expect="INVALID_INPUT")
        send("place.top","INVALID_INPUT",bounds=[10,106,11,107],rank="RATING_DESC",k=v)
        send("draft.save","INVALID_INPUT",revision=v,confirmed=True)
        edit("SET_TRIP",trip=dict(trip,party_size=v),expect="INVALID_INPUT")
    edit("ADD",stop=point(1),expect="INVALID_INPUT")
    assert send("redo")["changed"]
    send("undo")
    edit("SET_TRIP",trip=dict(trip,title="Tên mới",budget=50000,party_size=3))
    assert not send("redo")["changed"]
    assert send("legs.missing",pairs=pairs)["pairs"]==[]
    edit("SET_TRIP",trip=dict(trip,start_lat=10.8))
    assert send("legs.missing",pairs=pairs)["pairs"]==pairs[:1]
    send("undo")
    send("legs.load",legs=legs)
    send("redo")
    assert send("legs.missing",pairs=pairs)["pairs"]==pairs[:1]
    send("legs.clear")
    assert send("legs.missing",pairs=pairs)["pairs"]==pairs
    for i in range(3,20):
        edit("ADD",i,stop=point(i))
    edit("ADD",20,stop=point(20),expect="INVALID_INPUT")
    edit("MOVE",19,to=0)
    edit("REMOVE")
    send("legs.upsert",manual=True,legs=legs)
    send("draft.save","INVALID_INPUT",revision=0,confirmed=False)
    send("draft.save","ID_CONFLICT",revision=0,confirmed=True,draft_id="D000088")
    send("draft.save","SAVED",revision=0,confirmed=True)
    send("draft.save","ALREADY_SAVED",revision=0,confirmed=True)
    edit("SET_VISIT",visit_minutes=30)
    send("draft.save","ID_CONFLICT",revision=0,confirmed=True)
    send("draft.save","SAVED",revision=1,confirmed=True)
    stop()
    p=start()
    opened=send("draft.open",draft_id=created["draft_id"])
    assert not send("legs.missing",pairs=pairs)["pairs"]
    assert opened["revision"]==2 and len(opened["draft"]["stops"])==19
    assert opened["draft"]["stops"][0]["visit_minutes"]==30
    stop()
    print("PASS session boundary, JSON, travel, redo and save")
