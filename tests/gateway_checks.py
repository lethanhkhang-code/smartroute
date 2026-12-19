"""Kiểm thử không gọi mạng, không ghi vào lịch sử thật."""
import io
import json
import os
import subprocess
import sys
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest.mock import patch
from urllib.error import HTTPError

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root))
with TemporaryDirectory() as tmp:
    db = str(Path(tmp)/"test.sqlite")
    os.environ.update(SR_CACHE=db, SR_DRAFTS=tmp)
    from gateway import app
    from gateway.cache import Cache
    from gateway.core import find_core_exe
    from gateway.llm import LlmClient
    from gateway.maps import MapRateLimit, MapsClient

    g = app.GATEWAY
    app.HISTORY_FILE = Path(tmp)/"history.jsonl"
    # Chi tra ket qua de chon; khoa hoac loi dich vu khong di qua response.
    search_json = {"results": [
        {"id": "place1", "poi": {"name": "Nha sach"}, "address": {"freeformAddress": "Quan 1"},
         "position": {"lat": 10.77, "lon": 106.69}},
        {"position": {"lat": 100, "lon": 106}},
    ]}
    with patch.dict(os.environ, TOMTOM_API_KEY="test-secret"), patch.object(
        g.maps, "api_key", "test-goong"
    ), patch.object(g.maps, "geocode", side_effect=MapRateLimit()), patch(
        "gateway.maps.urllib.request.urlopen"
    ) as fetch:
        fetch.return_value.__enter__.return_value = io.BytesIO(json.dumps(search_json).encode())
        result = app.manual.lookup(g.maps, "Nha sach", (10.77, 106.69))
        assert result == {"provider": "tomtom", "items": [
            {"place_id": "place1", "label": "Nha sach", "address": "Quan 1", "lat": 10.77, "lng": 106.69},
        ]}
        assert "countrySet=VN" in fetch.call_args.args[0]
        assert "geobias=" in fetch.call_args.args[0]
        street_results = {"results": [
            {"type": "POI", "poi": {"name": "Ga Ran Pho Di Bo"},
             "position": {"lat": 10.77, "lon": 106.69}},
            {"type": "Street", "address": {"freeformAddress": "Duong Nguyen Hue, Ho Chi Minh"},
             "position": {"lat": 10.77, "lon": 106.69}},
            {"type": "Street", "address": {"freeformAddress": "Hem 53 Nguyen Hue, Ho Chi Minh"},
             "position": {"lat": 10.77, "lon": 106.69}},
        ]}
        fetch.return_value.__enter__.return_value = io.BytesIO(json.dumps(street_results).encode())
        assert app.manual.lookup(g.maps, "pho di bo")["items"] == []
        fetch.return_value.__enter__.return_value = io.BytesIO(json.dumps(street_results).encode())
        items = app.manual.lookup(g.maps, "pho di bo Nguyen Hue")["items"]
        assert [item["label"] for item in items] == ["Duong Nguyen Hue, Ho Chi Minh"]
        fetch.side_effect = HTTPError("", 403, "", {}, None)
        assert app.manual.lookup(g.maps, "Nha sach khac") is None
    with patch.object(g.maps, "api_key", "test"), patch.object(g.maps, "geocode", return_value={
        "label": "Goong", "lat": 10, "lng": 106,
    }), patch.object(g.maps, "tomtom_search") as fallback:
        assert app.manual.lookup(g.maps, "Quan 1")["provider"] == "goong"
        fallback.assert_not_called()

    from datetime import date
    from gateway.maps import tomtom_windows, official_visit
    visit_date = date(2026, 12, 20)
    def shift(day, hour):
        return {"date": day, "hour": hour, "minute": 0}
    day = visit_date.isoformat()
    hours = {"timeRanges": [
        {"startTime": shift(day, 8), "endTime": shift(day, 11)},
        {"startTime": shift(day, 13), "endTime": shift(day, 17)},
        {"startTime": shift(day, 22), "endTime": shift("2026-12-21", 1)}
    ]}
    assert tomtom_windows(hours, visit_date) == [[480,660],[780,1020],[1320,1440]]
    assert tomtom_windows(hours, date(2026,12,21)) == [[0,60]]
    assert tomtom_windows(hours, date(2026,12,22)) == []
    assert tomtom_windows({}, visit_date) == []
    palace = dict(label="Dinh Doc Lap", lat=10.777209, lng=106.695627)
    museum = dict(label="Bao tang Chung tich Chien tranh", lat=10.77917, lng=106.692608)
    promenade = dict(label="Đường Nguyễn Huệ, Hồ Chí Minh", lat=10.773995, lng=106.703675)
    assert official_visit(promenade, visit_date)["price"] == 0
    assert official_visit(promenade, visit_date)["windows"] == [[0,1440]]
    assert official_visit(dict(promenade,lat=10.870772), visit_date) is None
    assert official_visit(palace, visit_date)["price"] == 40000
    assert official_visit(museum, visit_date)["windows"] == [[450,1050]]
    assert official_visit(dict(museum,lat=10.9), visit_date) is None
    assert official_visit(dict(palace,label="Cafe Dinh Doc Lap"), visit_date) is None
    with patch.object(g.maps, "tomtom_search", return_value=[dict(palace,label="Cafe",tomtom_hours=hours)]):
        assert g.maps.visit_info(dict(palace,label="Cafe"),visit_date,"goong")["windows"][0] == [480,660]
        assert not g.maps.visit_info(dict(palace,label="Cafe",lat=10.9),visit_date,"goong")

    # H1 tu dong dung TomTom cho chang thieu khi Goong gioi han.
    a = dict(id="START", lat=10.77, lng=106.69)
    b = dict(id="B", lat=10.78, lng=106.70)
    trip = dict(transport="MOTORBIKE")
    route_json = {"routes": [{
        "summary": {"travelTimeInSeconds": 121},
        "legs": [{"points": [{"latitude": p["lat"], "longitude": p["lng"]} for p in (a, b)]}],
    }]}
    goong_error = HTTPError("", 429, "", {}, None)
    with patch.dict(os.environ, TOMTOM_API_KEY="test"), patch.object(g.maps, "api_key", "test"), patch.object(
        g.maps, "_get_json", side_effect=goong_error
    ), patch("gateway.maps.urllib.request.urlopen") as fetch:
        fetch.return_value.__enter__.return_value = io.BytesIO(json.dumps(route_json).encode())
        assert app.manual.travel(g.maps, trip, a, b, False) == 3
        assert "travelMode=motorcycle" in fetch.call_args.args[0]
        points = [(a["lat"], a["lng"]), (b["lat"], b["lng"])]
        assert len(g.maps.tomtom_path(points, "motorcycle")) == 2
        assert fetch.call_count == 1
        fetch.side_effect = HTTPError("", 429, "", {}, io.BytesIO(b"{}"))
        assert app.manual.travel(g.maps, dict(transport="WALK"), a, b, False) is None
        assert "travelMode=pedestrian" in fetch.call_args.args[0]
        no_route = b'{"detailedError":{"code":"NO_ROUTE_FOUND"}}'
        fetch.side_effect = HTTPError("", 400, "", {}, io.BytesIO(no_route))
        assert app.manual.travel(g.maps, dict(transport="CAR"), a, b, False) == "NO_ROUTE"
        assert "travelMode=car" in fetch.call_args.args[0]
    # Khóa TomTom chỉ đi qua header từ máy chủ tới nhà cung cấp.
    tile = "/api/v1/traffic/14/13047/7698.png"
    with patch.dict(os.environ, TOMTOM_API_KEY=""), patch.object(app.traffic, "urlopen") as fetch:
        assert not g.config()[1]["traffic_configured"]
        assert app.traffic.fetch_tile(tile)[0] == 503
        os.environ["TOMTOM_API_KEY"] = "test-secret"
        assert g.config()[1]["traffic_configured"] and "test-secret" not in str(g.config())
        for bad in ["/api/v1/traffic/2/4/1.png", "/api/v1/traffic/23/1/1.png", tile + "/other"]:
            try:
                app.traffic.fetch_tile(bad)
            except ValueError:
                continue
            raise AssertionError("Invalid tile")
        fetch.assert_not_called()
        response = fetch.return_value.__enter__.return_value
        response.read.return_value = b"\x89PNG\r\n\x1a\n"
        response.headers = {"Cache-Control": "max-age=60"}
        assert app.traffic.fetch_tile(tile) == (200, response.read.return_value, "max-age=60")
        request = fetch.call_args.args[0]
        assert "test-secret" not in request.full_url
        assert request.get_header("Tomtom-api-key") == "test-secret"
        for code in (403, 429):
            fetch.side_effect = app.traffic.HTTPError(request.full_url, code, "", {}, None)
            assert app.traffic.fetch_tile(tile)[0] == code
    sample = g.sample()[1]
    sample["session_id"] = "A"
    plan = g.plan(sample)[1]
    assert plan["status"] == "OK"
    data = dict(session_id="A",plan_id=plan["plan_id"])
    assert g.save(dict(data, confirmed=True, session_id="B"))[0] == 422
    assert g.save(data)[0] == 422
    assert g.save(dict(data,confirmed=True))[0] == 200
    assert len(g.history()[1]["items"]) == 1
    report = g.draft(dict(data,edits=[dict(action="MOVE",index=0,to=1)]))[1]
    assert report["rows"][0]["id"] == plan["stops"][1]["id"]
    assert g.draft(dict(data,confirmed=True))[1]["draft_id"] == "D000001"

    saved = app.manual.run_commands([dict(op="draft.list")])[0]["items"][0]
    assert saved["stops"] == [s["name"] for s in plan["stops"]]
    # Mẫu giữ nguyên ma trận xe máy sau khi người dùng đổi qua lại.
    walk = g.plan(dict(sample, vehicle="walk"))[1]
    assert walk["status"] == "OK" and walk["total_min"] > plan["total_min"]
    assert g.plan(sample)[1]["total_min"] == plan["total_min"]
    g.save(dict(session_id="A", plan_id=walk["plan_id"], confirmed=True))
    assert [row["payload"]["vehicle"] for row in g.history()[1]["items"]] == ["bike", "walk"]

    car = g.plan(dict(sample, vehicle="car"))[1]
    assert car["status"] == "OK" and car["request"]["vehicle"] == "car"
    car_data = dict(session_id="A", plan_id=car["plan_id"], confirmed=True)
    with patch.object(app.manual, "run_commands", wraps=app.manual.run_commands) as cli:
        draft = g.draft(car_data)[1]
        trip = cli.call_args.args[0][0]["trip"]
        assert trip["transport"] == "CAR"
        assert draft["finish"] == trip["departure"] + car["total_min"]
    g.save(car_data)
    assert g.history()[1]["items"][-1]["payload"]["vehicle"] == "car"

    # Chat dùng ma trận đi bộ cục bộ, kể cả khi Goong ngoại tuyến.
    with patch.object(g.llm, "parse_request", return_value=sample["request"].copy()), \
         patch.object(g.maps, "search_candidates", return_value=sample["places"]), \
         patch.object(g.maps, "_get_json") as network:
        result = g.chat(dict(session_id="B", message="Đi thử", vehicle="walk",
                             start=dict(lat=10.77, lng=106.69)))[1]
        assert result["status"] == "OK" and result["request"]["vehicle"] == "walk"
        network.assert_not_called()
        with patch.object(app.manual, "run_commands", wraps=app.manual.run_commands) as cli:
            g.draft(dict(session_id="B", plan_id=result["plan_id"], confirmed=True))
            assert cli.call_args.args[0][0]["trip"]["transport"] == "WALK"

    for status, reason in [("MISSING","TRAVEL_MISSING"), ("NO_ROUTE","NO_ROUTE"), ("SNAP_FAILED","SNAP_FAILED")]:
        edges = [dict(e) for e in sample["travel_minutes"]]
        for edge in edges:
            if edge["from"] == "START":
                edge["status"] = status
                del edge["minutes"]
        failed = g.plan(dict(sample, travel_minutes=edges))[1]
        assert failed.get("reason") == reason, failed

    with patch("urllib.request.urlopen") as network:
        def reply(obj):
            network.return_value.__enter__.return_value.read.return_value=json.dumps(obj).encode()
        reply({"candidates":[{"content":{"parts":[{"text":'{"budget":150000,"max_wait_minutes":0,"dish":"bánh tráng"}'}]}}]})
        parsed = LlmClient("test").parse_request("test")
        assert parsed["budget"] == 150000 and parsed["max_wait_minutes"] == 0
        g.maps.api_key="test"
        reply({"result":{"place_id":"x","name":"Đình Phong Phú","geometry":{"location":{"lat":10.8,"lng":106.7}}}})
        g.maps.place_detail("x")
        network.reset_mock()
        assert g.maps.suggest("dinh ph",10,106)[0]["place_id"]=="x"
        reopened=Cache(db)
        assert reopened.suggest("ĐÌNH")[0]["name"]=="Đình Phong Phú"
        reopened.db.close()
        network.assert_not_called()
        g.maps.cache.put("place:c1", dict(name="Quán cà phê A", place_id="c1",
                                         address="Q1", lat=10.771, lng=106.69), 600)
        with patch.object(g.maps, "autocomplete", side_effect=app.MapRateLimit("429")):
            cafes = g.maps.search_candidates(10.77,106.69,["cafe"])
            assert len(cafes) == 1 and cafes[0]["cached"]
            try:
                g.maps.search_candidates(11,107,["cafe"])
            except app.MapRateLimit:
                pass
            else:
                raise AssertionError("Đã trả về quán ngoài bán kính")
        network.assert_not_called()
        points = [dict(id="x",lat=10.8,lng=106.7)]
        reply({"rows":[{"elements":[{"status":"OK","duration":{"value":90}}]}]})
        edges=g.maps.distance_matrix(10.7,106.6,points)
        assert edges[0]["minutes"]==2 and network.call_count==2
        assert g.maps.distance_matrix(10.7,106.6,points)==edges and network.call_count==2
        reply({"rows":[{"elements":[{"status":"OK","duration":{"value":240}}]}]})
        assert g.maps.distance_matrix(10.7,106.6,points,vehicle="car")[0]["minutes"] == 4
        assert "vehicle=car" in network.call_args.args[0].full_url
        g.maps.direction_polyline([(10.7,106.6),(10.8,106.7)],vehicle="car")
        assert "vehicle=car" in network.call_args.args[0].full_url
        network.side_effect=OSError("offline")
        estimated=g.maps.distance_matrix(10.75,106.67,points)
        assert len(estimated)==2 and all(e["estimated"] for e in estimated)
    exe=Path(find_core_exe())
    cmd=exe.with_name("local_graph"+exe.suffix)
    nodes=[dict(id=str(i),lat=10+i/1000,lng=106) for i in range(7)]
    graph=json.loads(subprocess.check_output([str(cmd)],input=json.dumps({"nodes":nodes}).encode()))
    assert len(graph)==42 and all(e["status"]=="OK" for e in graph)
    from gateway.places import PlaceBrowser, google_search, resolve_map_point
    with patch.object(g.maps,"autocomplete",return_value=[{"description":"Công viên X, Q1","place_id":"abc"}]), \
         patch.object(g.maps,"place_detail",return_value={"lat":10.7,"lng":106.6,"address":"Q1"}), \
         patch.object(g.maps,"_get_json",return_value={"result":{"types":["park"]}}):
        match = resolve_map_point(g.maps, dict(name="Cong vien X",lat=10.7,lng=106.6))
        assert match["category"]=="Công viên" and match["place_id"]=="abc"
        assert resolve_map_point(g.maps, dict(name="Cong vien X",lat=11,lng=106.6))["unmatched"]
        assert resolve_map_point(g.maps, dict(name="Trường Y",lat=10.7,lng=106.6))["unmatched"]
        assert resolve_map_point(g.maps, dict(pin=True,lat=10.7,lng=106.6))["unmatched"]
    browser = g.browser
    try:
        saved = browser.bookmark({"item":dict(name="Quán Đỏ",place_id="local",lat=10.7,lng=106.6),"save":True})
        assert browser.search({"text":"quan d"})["items"][0]["place_id"]=="local"
        assert browser.search({"mode":"region","bounds":[10.7,106.6,10.7,106.6]})["total"]==1
        assert browser.search({"mode":"region","bounds":[10.7,106.7,10.7,106.8]})["total"]==0
        with patch.dict(os.environ, GOOGLE_PLACES_API_KEY="demo"), patch("urllib.request.urlopen") as net:
            net.return_value.__enter__.return_value.read.return_value=b'{"places":[{"id":"test123"}]}'
            item=google_search("cafe")["items"][0]
        google=browser.bookmark({"item":{"name":"Quán quen","google_id":item["id"]},"save":True})["item"]
        assert "query_place_id=test123" in google["google_url"]
        assert PlaceBrowser(g.maps).search({"text":"quan q"})["items"][0]["name"]=="Quán quen"
        browser.bookmark({"item":google,"save":False})
        browser.bookmark({"item":saved["item"],"save":False})
        assert not browser.search({"mode":"saved"})["items"]
        assert browser.search({"mode":"region","bounds":[10.7,106.6,10.7,106.6]})["total"]==0
    finally:
        browser.close()
    g.maps.cache.db.close()
    print("PASS session, save, manual, Gemini, Trie, cache, matrix, graph")
