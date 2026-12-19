"""Hai lan khoi dong Gateway trong hai tien trinh, mot kho tam."""
from pathlib import Path
import sys, os, subprocess, json, tempfile
root=Path(__file__).resolve().parents[1]
if len(sys.argv)==2:
    cli=Path(sys.argv[1]).resolve()
    with tempfile.TemporaryDirectory() as folder:
        env=dict(os.environ,SR_DRAFTS=folder,SR_CACHE=str(Path(folder)/"cache.sqlite3"),
                 MANUAL_EXE=str(cli),SR_H2="OFF",GOONG_API_KEY="",GEMINI_API_KEY="",
                 TOMTOM_API_KEY="",GOONG_API_MAPTILES="",GOOGLE_PLACES_API_KEY="")
        for phase in ("write","read"):
            subprocess.run([sys.executable,"-B",__file__,str(cli),phase],check=True,env=env,timeout=30)
    print("PASS separate gateway processes, revision, walk, map failure and stale request")
    sys.exit()
sys.path.insert(0,str(root))
from gateway import app,manual
from unittest.mock import patch
def call(op,**params):
    return manual.dispatch(app.GATEWAY,dict(op=op,**params))
def reject(code,op,**params):
    try:
        call(op,**params)
    except manual.ManualError as err:
        assert err.code==code
    else:
        raise AssertionError(op)
fixture=[json.loads(x) for x in (root/"tests/manual/demo.jsonl").read_bytes().splitlines()]
trip=fixture[5]["trip"]
maps=app.GATEWAY.maps
with patch.object(maps,"distance_matrix",side_effect=AssertionError("H1 matrix fallback")), \
     patch.object(maps,"_get_json",side_effect=TimeoutError()) as fetch:
    if sys.argv[2]=="write":
        for fields in [dict(party_size=0),dict(deadline=600),dict(budget=-1),dict(departure=2.5)]:
            reject("INVALID_INPUT","draft.create",trip=dict(trip,**fields),stops=[])
        call("draft.create",trip=trip,stops=[])
        call("place.add",place=fixture[1]["places"][0])
        result=call("edit",action="ADD",index=0,stop=fixture[5]["stops"][0])
        assert result["report"]["finish"] is None and not fetch.called
        reject("STALE","undo",version=result["version"]-1)
        reject("INVALID_INPUT","draft.close")
        assert not call("draft.list")["items"]
        with patch.object(maps,"api_key","mock"):
            result=call("edit",action="SET_TRIP",trip=dict(trip,transport="MOTORBIKE"))
            assert fetch.called and "MISSING_TRAVEL" in result["report"]["issues"]
            fetch.reset_mock()
            call("legs.upsert",manual=True,legs=fixture[6]["legs"][:1])
            call("session.state")
            assert not fetch.called
        assert call("draft.save",revision=0,confirmed=True)["status"]=="SAVED"
    else:
        item,=call("draft.list")["items"]
        result=call("draft.open",draft_id=item["id"])
        assert result["report"]["finish"]==700 and result["revision"]==1
        assert call("draft.save",revision=1,confirmed=True)["status"]=="ALREADY_SAVED"
manual.close()
maps.cache.db.close()
