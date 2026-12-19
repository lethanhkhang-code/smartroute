"""Bộ kiểm thử tích hợp end-to-end H2 (chạy từ thư mục gốc; --strict thất bại khi còn TODO)."""

import argparse
import json
import subprocess
import sys
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

# Thêm thư mục gốc h2 vào sys.path để nạp core_client
ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from gateway import core as c

# Thư mục chứa dữ liệu mẫu (fixtures) kiểm thử
F = ROOT / "tests/fixtures"


# --- Hàm trợ giúp đọc fixture và thực thi kiểm thử ---

# Đọc và giải mã tệp JSON fixture theo tên
def fixture(name):
    return json.loads((F / (name + ".json")).read_text(encoding="utf8"))


# Kiểm tra điều kiện khẳng định và ném AssertionError khi sai
def check(condition, detail):
    if not condition:
        raise AssertionError(detail)


# Trích xuất body từ CoreResult; chuyển NOT_IMPLEMENTED sang NotImplementedError
def result(r):
    if (
        r.body.get("code") == "INTERNAL"
        and r.body.get("message", "").startswith("NOT_IMPLEMENTED:")
    ):
        raise NotImplementedError(r.body["message"])
    return r.body


# Chạy bộ contract_tests C++ theo owner và kiểm tra dòng chứa token
def cpp(owner, token):
    exe = Path(c.find_core_exe()).with_name("contract_tests" + Path(c.find_core_exe()).suffix)
    # Chạy trong thư mục tạm để tránh sinh tệp rác
    with tempfile.TemporaryDirectory() as work:
        run = subprocess.run(
            [str(exe), owner],
            cwd=work,
            capture_output=True,
            text=True,
            timeout=30,
        )
    # Tìm dòng kết quả chứa token mục tiêu
    line = next((s for s in run.stdout.splitlines() if token in s), "")
    if line.startswith("TODO"):
        raise NotImplementedError(line)
    check(line.startswith("PASS"), line or run.stderr or token)


# Gọi lệnh plan qua core_client và xử lý trạng thái chưa cài đặt
def plan(data, provider="matrix", prices="", directory=None):
    return result(c.run_plan(data, provider, prices, directory))


# --- Điểm vào chính thực thi danh sách bài kiểm thử tích hợp ---

# Phân tích cờ CLI, chạy toàn bộ ca kiểm thử IT01–IT12 và xuất mã thoát
def main():
    # Đọc cờ dòng lệnh --strict và --bench
    parser = argparse.ArgumentParser()
    parser.add_argument("--strict", action="store_true")
    parser.add_argument("--bench", action="store_true")
    args = parser.parse_args()
    counts = {"PASS": 0, "TODO": 0, "FAIL": 0}

    # Bọc thực thi một ca kiểm thử và thống kê PASS / TODO / FAIL
    def test(name, fn):
        try:
            fn()
            state, detail = "PASS", ""
        except NotImplementedError as exc:
            state, detail = "TODO", str(exc)
        except Exception as exc:
            state, detail = "FAIL", repr(exc)
        counts[state] += 1
        print(state, name, detail)

    # Đối chiếu đầu ra lệnh plan với tệp expected fixture tương ứng
    def case(name):
        actual = plan(fixture(name + "_input"))
        expected = fixture(name + "_expected")
        # Riêng plan_ok kiểm tra kiểu số nguyên của stats thay vì khớp giá trị thời gian
        if name == "plan_ok":
            stats = actual.pop("stats", {})
            expected.pop("stats")
            check(
                all(
                    isinstance(stats.get(k), int)
                    for k in ("nodes", "searches", "elapsed_ms")
                ),
                actual,
            )
        check(all(actual.get(k) == v for k, v in expected.items()), actual)

    # Kiểm tra tra cứu giá từ danh mục prices.csv khi đầu vào thiếu giá
    def prices():
        x = fixture("plan_ok_input")
        for p in x["places"]:
            p["price"] = None
        check(
            plan(x, prices=str(F / "prices.csv")).get("budget_used") == 100000,
            "catalog",
        )

    # Kiểm tra chế độ đồ thị offline trên hai bộ dữ liệu small và medium
    def graph():
        x = fixture("plan_ok_input")
        x["request"]["departure_at"] = "2026-12-15T10:59:00+07:00"
        x["travel_minutes"] = []
        for dataset in ("small", "medium"):
            y = plan(x, "graph", directory=str(F / dataset))
            check(y.get("status") == "OK" and y["total_min"] == 62, y)
            check(
                all(s["path"] and s["travel_minutes"] == 1 for s in y["stops"]),
                y,
            )

    # Kiểm tra trả về lý do PRICE_UNKNOWN khi địa điểm bắt buộc thiếu giá
    def missing():
        x = fixture("plan_ok_input")
        x["places"][1]["price"] = None
        y = plan(x)
        check(y.get("reason") == "PRICE_UNKNOWN", y)

    # Kiểm tra lưu trùng tuần tự (retry) hoặc đồng thời (concurrent) bảo toàn 1 dòng lịch sử
    def save(parallel):
        payload = json.loads(fixture("save_input")["payload_canonical"])
        with tempfile.TemporaryDirectory() as d:
            path = Path(d) / "history.jsonl"

            # Gửi một yêu cầu lưu vào tệp lịch sử tạm
            def send(_):
                return result(c.run_save(payload, str(path)))

            # Thực thi song song 2 luồng hoặc tuần tự 2 lần
            if parallel:
                with ThreadPoolExecutor(2) as pool:
                    rows = list(pool.map(send, range(2)))
            else:
                rows = [send(0), send(1)]

            # Phải có đúng một SAVED và một ALREADY_SAVED cùng route_id
            check(
                sorted(row["status"] for row in rows)
                == ["ALREADY_SAVED", "SAVED"],
                rows,
            )
            check(
                all(
                    row["route_id"] == fixture("save_expected")["route_id"]
                    for row in rows
                ),
                rows,
            )
            # Xác nhận tệp JSONL chỉ ghi đúng 1 dòng hợp lệ
            lines = path.read_text(encoding="utf8").splitlines()
            check(
                len(lines) == 1 and json.loads(lines[0])["payload"] == payload,
                lines,
            )

    # Chạy kịch bản benchmark tổng hợp 15 địa điểm, 4 điểm dừng (T40)
    def bench():
        x = fixture("plan_ok_input")
        x["places"] = fixture("places")[:15]
        x["request"].update(
            min_stops=4,
            max_stops=4,
            time_minutes=600,
            meal_windows=[
                dict(tag="food", meal=m, start=640, end=1240)
                for m in ("LUNCH", "DINNER")
            ],
        )
        # Dựng ma trận thời gian đầy đủ 3 phút giữa mọi cặp điểm khác nhau
        ids = ["START"] + [p["id"] for p in x["places"]]
        x["travel_minutes"] = [
            {"from": u, "to": v, "status": "OK", "minutes": 3}
            for u in ids
            for v in ids[1:]
            if u != v
        ]
        # Đo thời gian chạy cho cả ca đủ ngân sách (OK) và thiếu ngân sách (FALLBACK)
        for budget in (500000, 1):
            x["request"]["budget"] = budget
            start = time.perf_counter()
            y = plan(x, "fake")
            print(
                "budget",
                budget,
                "wall_s",
                round(time.perf_counter() - start, 3),
                y.get("stats"),
            )
            check(y.get("status") == ("OK" if budget > 1 else "FALLBACK"), y)

    # Chạy lần lượt các bài kiểm thử tích hợp IT01–IT12 và các ca biên
    test("IT01 JSON", lambda: cpp("N1", "JsonIO: doc sample"))
    test("IT02 prices", prices)
    test("IT03 CSV", lambda: cpp("N2", "GraphIO: doc CSV"))
    test("IT04 Dijkstra", lambda: cpp("N3", "T12 Dijkstra"))
    test("IT05 snap", lambda: cpp("N2", "Snapper: bo nut"))
    test("IT06 provider", lambda: cpp("N3", "T42/T43"))
    test("IT07 planner", lambda: cpp("N1", "T17/T52"))
    test("IT08 group", lambda: case("plan_ok"))
    test("IT09 unknown", missing)
    test("IT10 retry", lambda: save(False))
    test("IT11 concurrent", lambda: save(True))
    test("IT12 offline core", graph)
    for name in ("fallback", "invalid"):
        test(name, lambda: case(name))
    # Chạy thêm benchmark khi có cờ --bench
    if args.bench:
        test("T40 synthetic", bench)

    # In tổng kết và thoát với mã lỗi nếu có FAIL (hoặc còn TODO khi --strict)
    print(counts)
    sys.exit(int(bool(counts["FAIL"] or (args.strict and counts["TODO"]))))


if __name__ == "__main__":
    main()
