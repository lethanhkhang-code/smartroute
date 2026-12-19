"""Kiem thu H2 voi API mo phong, goi planner C++ that. Chay tu goc source."""
import json
import os
from pathlib import Path
import sys
import tempfile
from unittest.mock import patch
from urllib.error import HTTPError

root = Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root))
tmp = tempfile.TemporaryDirectory()
os.environ.update(SR_CACHE=tmp.name+"/h2.db",SR_DRAFTS=tmp.name,
                  CORE_EXE=str(root/"build-ON"/("smartroute.exe" if os.name=="nt" else "smartroute")))
for name in ["GEMINI_API_KEY","GOONG_API_KEY","ANTHROPIC_API_KEY","TOMTOM_API_KEY"]:
    os.environ[name] = ""
from gateway import activities, app, manual
from gateway.maps import matches_district
from gateway.schema import normalize_request

g = app.GATEWAY
m = g.maps
passed = []
def check(label, value):
    assert value, label
    passed.append(label)

base = dict(start_label="Bến Thành", departure_at="2026-12-19T10:00:00+07:00",
            required_interests=["food"],time_minutes=240,budget=500000)
def parse(changes,prev=None):
    with patch.object(g.llm,"_generate",return_value=json.dumps(changes)):
        return g.llm.parse_request("test",prev)
def chat(sid,message,parsed,vehicle="bike"):
    with patch.object(g.llm,"_generate",return_value=json.dumps(parsed)):
        return g.chat(dict(session_id=sid,message=message,vehicle=vehicle))[1]

def details(pid):
    return dict(name=pid,address=pid+", Bến Thành, Hồ Chí Minh",lat=10.772,lng=106.7,
                place_id=pid,types=[],rating=4.2)
def suggestions(query,*args,**kwargs):
    return [dict(place_id=query+" "+str(i),description=query+" "+str(i)) for i in range(8)]
def geo(text):
    return dict(label=text,place_id=text.split(",")[0],lat=10.77,lng=106.7)

with patch("urllib.request.urlopen",side_effect=AssertionError("Unexpected network")):
    a=parse(base)
    check("default radius",a["max_distance_km"]==15)
    check("explicit radius",parse(dict(radius_explicit=True,max_distance_km=2),a)["max_distance_km"]==2)
    check("budget edit",parse(dict(budget=300000),a)["time_minutes"]==240)
    check("scope",normalize_request(parse(dict(budget_scope="PER_PERSON",party_size=2),a))["budget"]==1000000)
    check("new trip",parse(dict(intent="new"),a)["start_label"]=="")
    check("preferences",parse(dict(intent="new"),dict(a,favorite_tags=["cafe"]))["favorite_tags"]==["cafe"])
    check("invalid tags",parse(dict(required_interests=["invalid","food","food"]))["required_interests"]==["food"])
    check("unknown start",chat("empty","đi đâu",{})["route"]["reason"]=="NEED_DETAILS")
    check("unknown activity",chat("empty2","đi chơi",{"start_label":"A"})["route"]["reason"]=="NEED_DETAILS")
    check("unknown time",chat("empty3","chiều nay",dict(base,ask_time=True))["route"]["reason"]=="NEED_DETAILS")
    check("too many",chat("many","test",dict(base,required_interests=["food","cafe","shopping","nature","checkin"]))["route"]["reason"]=="NEED_DETAILS")
    from gateway.maps import matches_area, matches_place_name
    check("pho restaurant",matches_place_name("Phở Ngọc","phở"))
    check("pho unaccented restaurant",matches_place_name("Pho Ngoc","phở"))
    check("reject bun dau pho",not matches_place_name("Bún Đậu Hà Nội Phố","phở"))
    check("phu nhuan ward",matches_area("Phở Ngọc, Đức Nhuận, Hồ Chí Minh","Phú Nhuận"))
    check("other ward",not matches_area("Phở Ngọc, Bến Thành, Hồ Chí Minh","Phú Nhuận"))
    with patch.object(m,"geocode",side_effect=geo):
        airport_message="Ghé ga quốc nội sân bay Tân Sơn Nhất đón bạn, sau đó đi ăn phở"
        wrong=dict(base,targets={"checkin":"Công viên Gia Định"},required_interests=["checkin","food"])
        with patch.object(g.llm,"_generate",return_value=json.dumps(wrong)):
            request=g.parse(dict(message=airport_message,session_id="airport"))[1]["request"]
        check("airport target",request["targets"]["checkin"]=="Ga Quốc Nội Sân Bay Tân Sơn Nhất")
        check("airport before pho",request["visit_order"]==["checkin","food"] and request["dish"]=="phở")
    check("district exact",matches_district("ABC, Quận 1, Hồ Chí Minh","Quận 1"))
    check("district boundary",not any(matches_district(f"ABC, Quận {i}, Hồ Chí Minh","Quận 1") for i in [10,11,12]))
    check("ward",matches_district("ABC, Bến Thành, Hồ Chí Minh","Quận 1"))
    hours={"periods":[{"open":{"day":5,"time":"2200"},"close":{"day":6,"time":"0200"}}]}
    check("midnight",activities.opening_windows(hours,base["departure_at"])==[[0,120]])
    check("closed day",activities.opening_windows(hours,"2026-12-20")==[])
    check("no hours",activities.opening_windows(None,"2026-12-20")==None)
    check("budget reason","ngân sách" in activities.reason_message(dict(reason="OVER_BUDGET")))
    check("time reason","thời gian" in activities.reason_message(dict(reason="TIME_TOO_SHORT")))
    original=m.distance_matrix
    with patch.object(m,"geocode",side_effect=geo), patch.object(m,"autocomplete",side_effect=suggestions), patch.object(m,"place_detail",side_effect=details), patch.object(m,"direction_polyline",return_value=[]),patch.object(m,"distance_matrix",side_effect=lambda **kw: original(kw["start_lat"],kw["start_lng"],kw["places"],kw["vehicle"],offline=True)):
        groups=["food","cafe","nature"]
        places=m.search_candidates(10.77,106.7,groups)
        check("12 candidates",len(places)==12)
        check("balanced",all(sum(t in p["tags"] for p in places)==4 for t in groups))
        check("exclude",all(p["id"]!=places[0]["id"] for p in m.search_candidates(10.77,106.7,groups,excluded=[places[0]["id"]])))
        check("name match",m.search_candidates(10.77,106.7,["checkin"],targets={"checkin":"Phố đi bộ Nguyễn Huệ"})[0]["name"]=="Phố đi bộ Nguyễn Huệ")
        with patch.object(m,"place_detail",return_value=details("Phở bò")):
            check("reject wrong checkin",not m.search_candidates(10.77,106.7,["checkin"]))
            check("reject wrong cinema",not m.search_candidates(10.77,106.7,["entertainment"],cinema_area="Quận 1"))
        check("strict",chat("strict","Chỉ dùng giá đã xác minh",dict(base,budget_mode="STRICT"))["route"]["reason"]=="PRICE_UNVERIFIED")
        check("unaffordable",chat("tiny","test",dict(base,budget=100))["status"]=="FALLBACK")
        check("rating",chat("rating","test",dict(base,min_rating=4.9))["status"]=="FALLBACK")
        tea = dict(base, dish="trà sữa", required_interests=["cafe","nature"],
                   visit_order=["cafe","nature"], queries={"cafe":"tra sua","nature":"cong vien"},
                   min_stops=2,max_stops=2,budget=150000,time_minutes=180,policy="COST")
        result = chat("tea","Uống trà sữa rồi đi công viên",tea)
        check("milk tea and park",result["status"]=="OK" and len(result["route"]["stops"])==2)
        check("no extra meal",result["request"]["required_interests"]==["cafe","nature"])
        meal = dict(base,dish="lẩu",required_interests=["food","cafe"],queries={"cafe":"trà sữa"})
        check("meal plus tea",chat("meal","ăn lẩu rồi uống trà sữa",meal)["request"]["required_interests"]==["food","cafe"])
        family = dict(base,budget=600000,budget_mode="STRICT",party_size=3,
                      required_interests=["nature","food"],min_stops=2,max_stops=2)
        family_message = "Muốn đi Thảo Cầm Viên rồi ăn trưa. Ưu tiên quán gần Thảo Cầm Viên."
        def zoo_detail(pid):
            if pid=="Thảo Cầm Viên":
                return dict(details(pid),types=["zoo"])
            return details(pid)
        with patch.object(m,"place_detail",side_effect=zoo_detail):
            result=chat("family",family_message,family,"car")
        check("family budget is a cap",result["request"]["budget_mode"]=="FLEXIBLE" and result["request"]["budget"]==600000)
        check("zoo before lunch",result["status"]=="OK" and result["route"]["stops"][0]["name"]=="Thảo Cầm Viên")
        check("zoo visit estimate",result["route"]["stops"][0]["visit_minutes"]==135)
        plan=chat("rain","test",dict(base,required_interests=["cafe","checkin"],
                  targets={"checkin":"Phố đi bộ Nguyễn Huệ"},visit_order=["cafe","checkin"],budget=300000),"walk")
        update=chat("rain","Giữ quán cà phê, đổi sang bảo tàng",dict(intent="edit",
                    required_interests=["cafe","history"],visit_order=["cafe","history"],
                    replace_tags=["checkin"],keep_tags=["cafe"]),"walk")
        check("rain preserves cafe",plan["route"]["stops"][0]["id"]==update["route"]["stops"][0]["id"])
        check("rain preserves transport and budget",update["request"]["vehicle"]=="walk" and update["request"]["budget"]==300000)
        check("rain replaces promenade","tàng" in update["route"]["stops"][1]["name"])
        mall = "Vincom Center Đồng Khởi"
        lobby = dict(details("Sảnh Lê Thánh Tôn"),address="Sảnh Lê Thánh Tôn, "+mall+", 72 Lê Thánh Tôn",types=["shopping_mall"])
        with patch.object(m,"place_detail",return_value=lobby):
            found=m.search_candidates(10.77,106.7,["shopping"],targets={"shopping":mall})
            check("mall lobby",len(found)==1 and found[0]["name"].startswith(mall))
            check("different mall",not m.search_candidates(10.77,106.7,["shopping"],targets={"shopping":"Vincom Thủ Đức"}))
            lobby["types"]=["restaurant"]
            check("shop inside mall",not m.search_candidates(10.77,106.7,["shopping"],targets={"shopping":mall}))
        chain=["entertainment","food","nature"]
        first=chat("main","xem phim ở Quận 1 rồi đi ăn rồi ghé công viên",dict(base,required_interests=chain,time_minutes=360))
        check("planner",first["status"]=="OK")
        stops=first["route"]["stops"]
        check("order",["phim" in stops[0]["name"],"ăn" in stops[1]["name"],"viên" in stops[2]["name"]]==[True]*3)
        check("ticket",stops[0]["visit_minutes"]==135)
        check("parking",first["route"]["expenses"]["parking"]==15000)
        other=chat("main","Đổi món thành lẩu",dict(intent="edit",dish="lẩu",replace_tags=["food"]))
        assert other["status"]=="OK", other["answer"]
        updated=other["route"]["stops"]
        check("lock cinema",updated[0]["id"]==stops[0]["id"])
        check("lock park",updated[2]["id"]==stops[2]["id"])
        check("hotpot",updated[1]["visit_minutes"]==90 and updated[1]["id"]!=stops[1]["id"])
        check("repeat",chat("main","Cho mình xem lại lịch trình mới.",{})["plan_id"]==other["plan_id"])
        check("isolation","cinema_area" not in g.sessions["empty"] or not g.sessions["empty"]["cinema_area"])
        check("walk",chat("walk","test",base,"walk")["route"]["expenses"]["parking"]==0)
        car=chat("car","test",base,"car")["route"]
        check("one meal",len(car["stops"])==1)
        check("car",car["expenses"]["parking"]==20000*len(car["stops"]))
    with patch.object(m,"api_key","test"),patch.object(m.cache,"get",return_value=dict(time=["2026-12-19T10:00"],precipitation_probability=[85])):
        check("weather","85%" in m.rain_advice(first["request"],first["route"]))
    with patch.object(g.llm,"haiku_key","test"), \
         patch.object(g.llm,"_call_gemini",return_value="invalid"), \
         patch.object(g.llm,"_call_haiku",return_value='{"budget":150000}'):
        check("invalid Gemini JSON",json.loads(g.llm._generate("system","test",True))["budget"]==150000)
    with patch.object(g.llm,"haiku_key","test"), \
         patch.object(g.llm,"_call_haiku",return_value='{"food":"nhà hàng","nature":"vườn thú"}'):
        check("approved aliases",g.llm.retry_queries("test",{"food":["nhà hàng"],"nature":["park"]})=={"food":"nhà hàng"})
    recovered={"status":"OK"}
    with patch.object(g.llm,"retry_queries",return_value={"food":"nhà hàng"}) as haiku, \
         patch.object(g,"plan",return_value=(200,recovered)) as planner:
        payload={"request":base}
        g.retry_missing_places(payload,{"missing_tags":["food"]},"test")
        check("retry same request",planner.call_args.args[0] is payload)
        check("retry only search",planner.call_args.kwargs=={"retry_queries":{"food":"nhà hàng"}})
        with patch.object(g.llm,"retry_queries",return_value={}) as protected:
            g.retry_missing_places({"request":dict(base,dish="lẩu")},{"missing_tags":["food"]},"test")
            check("explicit dish preserved",protected.call_args.args[1]=={})
    points = [(10,106),(11,107),(12,108)]
    first = [[106,10],[107,11]]
    second = [[107,11],[108,12]]
    for backup_line in [[], second]:
        with patch.object(m,"direction_polyline",side_effect=[first,[]]), patch.object(
            m,"tomtom_path",return_value=backup_line
        ) as backup:
            result = m.route_lines(points,"bike")
            backup.assert_called_once_with(points[1:],"motorcycle",None)
            check("preserve individual legs",result["route_segments"] == [first,backup_line])
            expected = first + second[1:] if backup_line else []
            check("avoid bridging missing roads",result["route_geometry"] == expected)
    for error in [429,503,403]:
        with patch.object(g.llm,"api_key","test"),patch.object(g.llm,"haiku_key","test"),patch.object(g.llm,"_call_haiku",return_value="ok") as haiku,patch("time.sleep"),patch("urllib.request.urlopen",side_effect=HTTPError("",error,"",{},None)):
            try:
                g.llm._generate("system","question",True)
            except RuntimeError:
                assert error==403
            check("fallback "+str(error),haiku.called==(error!=403))
manual.close()
m.cache.db.close()
tmp.cleanup()
print("PASS",len(passed),passed)


