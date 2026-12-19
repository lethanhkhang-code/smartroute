#include "sr/Utf8Args.h"
// [Owner: N1] SmartRoute V2.3 - main.cpp
// Điểm vào CLI (plan/save/history), xử lý lỗi và ghép các thành phần lõi; stdout đúng một dòng JSON.
#include <chrono>
#include <cstdio>
#include <iostream>
#include <map>
#include <memory>
#include <string>
#include <vector>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

#include "sr/Common.h"
#include "sr/GraphIO.h"
#include "sr/GraphTravelProvider.h"
#include "sr/JsonIO.h"
#include "sr/Planner.h"
#include "sr/PriceCatalog.h"
#include "sr/Repository.h"
#include "sr/SaveService.h"
#include "sr/Scoring.h"
#include "sr/Snapper.h"

namespace {

using namespace sr;

// --- Phân tích cờ dòng lệnh ---

// Đọc các cờ dạng --key hoặc --key=value từ argv[2..argc-1]; ném InvalidInput nếu sai tiền tố
std::map<std::string, std::string> parseFlags(int argc, const std::vector<std::string>& argv) {
    std::map<std::string, std::string> f;
    // Duyệt từng tham số cờ sau tên lệnh con
    for (int i = 2; i < argc; ++i) {
        std::string a = argv[i];
        // Kiểm tra tiền tố bắt buộc "--"
        if (a.rfind("--", 0) != 0) {
            throw InvalidInput("bad argument: " + a);
        }
        // Tách khóa và giá trị theo dấu '=' đầu tiên
        auto eq = a.find('=');
        f[a.substr(2, eq == std::string::npos ? std::string::npos : eq - 2)] =
            eq == std::string::npos ? "" : a.substr(eq + 1);
    }
    return f;
}

// Tra giá trị cờ k hoặc trả về mặc định dflt nếu không có
std::string flag(const std::map<std::string, std::string>& f, const std::string& k, const std::string& dflt) {
    // Tìm khóa trong bản đồ cờ
    auto it = f.find(k);
    return it == f.end() ? dflt : it->second;
}

// Đọc cờ số nguyên dương (tối đa 12 chữ số thập phân); ném InvalidInput nếu không hợp lệ
long long positiveNumber(const std::map<std::string, std::string>& f, const std::string& k) {
    // Lấy chuỗi giá trị cờ
    const std::string v = flag(f, k, "");
    // Kiểm tra khác rỗng, độ dài, toàn chữ số và giá trị > 0
    if (v.empty() || v.size() > 12 || v.find_first_not_of("0123456789") != std::string::npos || std::stoll(v) <= 0) {
        throw InvalidInput("--" + k + " must be a positive integer");
    }
    return std::stoll(v);
}

// --- Điều phối các lệnh CLI ---

// Thực thi lệnh plan: kiểm tra cờ, đọc JSON, nạp giá, dựng provider, lập lịch và xuất kết quả
int runPlan(const std::map<std::string, std::string>& flags) {
    // Kiểm tra cờ dòng lệnh trước khi đọc stdin
    const ProviderKind kind = parseProvider(flag(flags, "provider", "matrix"));
    SearchLimits limits;
    if (flags.count("max-nodes")) {
        // Ghi đè giới hạn số nút duyệt mỗi lần tìm
        limits.maxNodesPerSearch = static_cast<std::size_t>(positiveNumber(flags, "max-nodes"));
    }
    if (flags.count("time-ms")) {
        // Ghi đè giới hạn tổng thời gian tìm kiếm
        limits.totalTime = std::chrono::milliseconds(positiveNumber(flags, "time-ms"));
    }

    // Phân tích JSON đầu vào từ stdin
    CoreInput in = parseCoreInput(std::cin, kind);
    const Request& req = *in.request;

    // Bổ sung giá từ bảng giá riêng (N2) nếu có cờ --prices
    PlaceCatalog places;
    const std::string pricesPath = flag(flags, "prices", "");
    if (!pricesPath.empty()) {
        // Tải bảng giá CSV và trích ngày khởi hành YYYY-MM-DD
        const PriceCatalog prices = PriceCatalog::loadCsv(pricesPath);
        const std::string today = req.fields().departureAt.substr(0, 10);
        // Sao chép từng địa điểm kèm giá đã giải quyết
        for (const Place* p : in.places.all()) {
            places.add(std::make_unique<Place>(p->withPrice(prices.resolve(p->id(), p->price(), today))));
        }
    } else {
        // Sao chép nguyên bản danh mục địa điểm
        for (const Place* p : in.places.all()) {
            places.add(std::make_unique<Place>(*p));
        }
    }
    // Lấy danh sách con trỏ ứng viên cho Planner
    const std::vector<const Place*> candidates = places.all();

    // Chọn một nguồn thời gian di chuyển cho lần chạy hiện tại
    std::unique_ptr<Graph> graph;
    std::unique_ptr<Snapper> snapper;
    std::unique_ptr<GraphTravelProvider> graphTimes;
    const ITravelTimeProvider* times = &in.matrix;  // Mặc định dùng matrix hoặc fake
    if (kind == ProviderKind::Graph) {
        // Nạp đồ thị OSM và khởi tạo bộ gắn nút + provider đồ thị
        const std::string dir = flag(flags, "graph-dir", "data/osm");
        graph = std::make_unique<Graph>(loadGraphCsv(dir + "/nodes.csv", dir + "/edges.csv"));
        snapper = std::make_unique<Snapper>(*graph);
        graphTimes = std::make_unique<GraphTravelProvider>(*graph, *snapper);

        // Gom điểm xuất phát cùng toàn bộ ứng viên để chuẩn bị ma trận đường đi
        std::vector<std::pair<std::string, Coordinates>> pts{{kStartId, req.fields().start}};
        for (const Place* p : candidates) {
            pts.emplace_back(p->id(), p->pos());
        }
        // Chạy tiền xử lý gắn nút và Dijkstra
        graphTimes->prepare(pts);
        times = graphTimes.get();
    }

    // Khởi tạo chính sách chấm điểm và chạy bộ lập lịch
    const auto policy = makePolicy(req.policy());
    const PlanOutcome out = Planner(*times, *policy, limits).plan(req, candidates);

    // Xuất kết quả JSON ra stdout và ghi thống kê ra stderr
    writePlanResult(std::cout, out, req, *times);
    std::cerr << "[sr] info plan nodes=" << out.stats.totalNodes << " searches=" << out.stats.searches
              << " ms=" << out.stats.elapsedMs << " provider=" << times->name() << '\n';
    return exitcode::kOk;
}

// Thực thi lệnh history: đọc kho lịch sử và in danh sách JSON
int runHistory(const std::map<std::string, std::string>& flags) {
    // Kiểm tra tham số bắt buộc --history
    const std::string path = flag(flags, "history", "");
    if (path.empty()) {
        throw InvalidInput("history: --history=FILE is required");
    }
    // Đọc toàn bộ bản ghi lịch sử từ tệp JSON
    const JsonRouteRepository repo(path);
    const auto rows = repo.loadAll();
    // Ghi JSON danh sách lịch sử ra stdout
    writeHistoryResult(std::cout, rows);
    return exitcode::kOk;
}

// Thực thi lệnh save: đọc payload từ stdin, lưu vào kho và ánh xạ mã thoát
int runSave(const std::map<std::string, std::string>& flags) {
    // Kiểm tra tham số bắt buộc --history
    const std::string history = flag(flags, "history", "");
    if (history.empty()) {
        throw InvalidInput("save: --history=FILE is required");
    }
    // Đọc dữ liệu lưu từ stdin và gọi dịch vụ lưu
    const SaveInput in = parseSaveInput(std::cin);
    JsonRouteRepository repo(history);
    const SaveStatus s = SaveService(repo).save(in.routeId, in.payload);

    // In JSON trạng thái lưu ra stdout
    writeSaveResult(std::cout, s, in.routeId);
    // Ánh xạ trạng thái lưu sang mã thoát quy ước
    switch (s) {
        case SaveStatus::Saved:
        case SaveStatus::AlreadySaved:
            return exitcode::kOk;
        case SaveStatus::IdConflict:
            return exitcode::kIdConflict;
        case SaveStatus::SaveFailed:
            return exitcode::kSaveFailed;
    }
    return exitcode::kSaveFailed;
}

}  // namespace

// Hàm main: thiết lập I/O, điều hướng lệnh con và chuyển ngoại lệ sang JSON lỗi + mã thoát
int main(int argc, char** argv) {
#ifdef _WIN32
    // Giữ nguyên luồng UTF-8 nhị phân, tránh chuyển đổi CRLF trên Windows
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    // Tắt đồng bộ hóa C/C++ stdio để tăng tốc đọc ghi
    std::ios::sync_with_stdio(false);

    try {
        // Lấy tên lệnh con và phân tích cờ
        const auto args = utf8Args(argc,argv);
        const std::string cmd = argc >= 2 ? args[1] : "";
        const auto flags = parseFlags(argc, args);

        // Điều hướng theo lệnh con
        if (cmd == "plan") {
            return runPlan(flags);
        }
        if (cmd == "history") {
            return runHistory(flags);
        }
        if (cmd == "save") {
            return runSave(flags);
        }
        // Báo lỗi cú pháp khi lệnh không hợp lệ
        throw InvalidInput("usage: smartroute plan|history|save [--flags]");
    } catch (const InvalidInput& e) {
        // Lỗi dữ liệu hoặc tham số đầu vào
        writeError(std::cout, ErrorCode::InvalidInput, e.what());
        return exitcode::kInvalidInput;
    } catch (const SearchInterrupted& e) {
        // Quá trình tìm kiếm bị ngắt theo giới hạn
        writeError(std::cout, ErrorCode::SearchInterrupted, std::string("Duyet bi ngat: ") + e.what());
        return exitcode::kSearchInterrupted;
    } catch (const DataError& e) {
        // Lỗi dữ liệu đồ thị, giá hoặc kho lưu trữ
        writeError(std::cout, ErrorCode::DataError, e.what());
        return exitcode::kDataError;
    } catch (const std::exception& e) {
        // Lỗi nội bộ không lường trước
        writeError(std::cout, ErrorCode::Internal, e.what());
        std::cerr << "[sr] error " << e.what() << '\n';
        return exitcode::kInternal;
    }
}
