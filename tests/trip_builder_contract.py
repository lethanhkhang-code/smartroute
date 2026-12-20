"""Diem moi va ghi chu: tao nguyen khoi, undo/redo, luu/mo, loi khong doi trang thai."""
import json
import subprocess
import sys
import tempfile
from pathlib import Path
from unittest.mock import Mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from gateway.navigation import describe

maps = Mock(api_key="test")
maps._get_json.return_value = {"routes":[{"legs":[{"duration":{"value":125}, "distance":{"value":1200},
    "steps":[{"html_instructions":"Turn <b>right</b> &amp; continue"}]}]}]}
maps._tomtom_route.return_value = {}
navigation = describe(maps, [(10.7,106.6),(10.8,106.7)], "bike")
assert navigation[0] == dict(minutes=3, meters=1200, instructions=["Turn right & continue"])
maps._get_json.side_effect = OSError("offline")
assert describe(maps, [(10.7,106.6),(10.8,106.7)], "bike")[0]["minutes"] is None

exe = str(Path(sys.argv[1]).resolve())
trip = dict(title="Trip with notes", date="2026-12-20", start_label="Start", transport="WALK",
            start_lat=10.77, start_lng=106.69, departure=540, deadline=1080,
            max_wait_minutes=15, party_size=1, budget=None, note="Mang áo mưa\nHẹn lúc 9h")
places = [dict(id="NEW"+str(i), name="New place "+str(i), lat=10.78+i*0.001, lng=106.7,
               tags=["cafe"], rating=None, visit_minutes=30, price=None,
               hours_source="UNKNOWN", windows=[]) for i in range(3)]
stops = [dict(id=p["id"], visit_minutes=30, estimate=None, meal="", note="Ghi chú "+p["id"]) for p in places]
with tempfile.TemporaryDirectory() as data:
    p = subprocess.Popen([exe, data], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    def send(op, expected=None, **params):
        p.stdin.write((json.dumps(dict(op=op, **params), ensure_ascii=False)+"\n").encode())
        p.stdin.flush()
        result = json.loads(p.stdout.readline())
        if expected:
            assert result.get("code", result["status"]) == expected, result
        else:
            assert result["status"] != "ERROR", result
        return result
    try:
        created = send("draft.create", trip=trip, stops=stops, places=places)
        original = created["draft"]
        assert original["trip"]["note"] == trip["note"]
        assert original["stops"][2]["place"]["name"] == places[2]["name"]
        send("edit", action="SET_NOTE", index=1, note="Thay đổi")
        assert send("undo")["draft"] == original
        assert send("redo")["draft"]["stops"][1]["note"] == "Thay đổi"
        no_op = send("edit", action="SET_NOTE", index=1, note="Thay đổi")
        assert no_op["changed"] is False
        before = no_op["draft"]
        send("edit", "INVALID_INPUT", action="SET_NOTE", index=1, note="x"*8001)
        assert send("session.state")["draft"] == before
        send("draft.create", "INVALID_INPUT", trip=trip, stops=stops, places=[places[0], places[0]], discard=True)
        assert send("session.state")["draft"] == before
        send("draft.create", "INVALID_INPUT", trip=trip, stops=stops*7, places=places, discard=True)
        assert send("session.state")["draft"] == before
        send("edit", action="MOVE", index=2, to=0)
        state = send("session.state")
        send("draft.save", "SAVED", revision=state["revision"], confirmed=True, draft_id=state["draft_id"])
        saved = send("session.state")["draft"]
        send("draft.close", discard=True)
        assert send("draft.open", draft_id=state["draft_id"])["draft"] == saved
        print("Trip builder contract: PASS")
    finally:
        p.stdin.close()
        p.wait(timeout=10)
