#include "sr/Repository.h"
#include "sr/FileLock.h"
#include "sr/HashMap.h"
#include <filesystem>
#include <fstream>
#include "N5Payload.h"

namespace sr {
namespace {
namespace fs = std::filesystem;

bool validTime(const std::string& value) {
    const std::string pattern = "0000-00-00T00:00:00Z";
    if (value.size() != pattern.size()) return false;
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (pattern[i] == '0') {
            if (value[i] < '0' || value[i] > '9') return false;
        } else if (value[i] != pattern[i]) return false;
    }
    const int year = std::stoi(value.substr(0,4));
    const int month = std::stoi(value.substr(5,2));
    const int day = std::stoi(value.substr(8,2));
    const bool leap = year%400 == 0 || (year%4 == 0 && year%100 != 0);
    const int days[] = {0,31,leap ? 29 : 28,31,30,31,30,31,31,30,31,30,31};
    return year > 0 && month >= 1 && month <= 12 && day >= 1 && day <= days[month] &&
           value.substr(11,2) < "24" && value.substr(14,2) < "60" && value.substr(17,2) < "60";
}

using history::validPayload;

std::string prefix(const SavedRoute& r) {
    return "{\"v\":1,\"route_id\":\"" + r.routeId + "\",\"saved_at\":\"" +
           r.savedAt + "\",\"payload\":";
}

bool parseLine(const std::string& line, SavedRoute& row) {
    // Khung co thu tu truong co dinh theo Repository.h. Payload co the chua dau ngoac.
    const std::string first = "{\"v\":1,\"route_id\":\"";
    const std::string second = "\",\"saved_at\":\"";
    const std::size_t timePos = first.size() + 64 + second.size();
    if (line.size() < timePos + 20 || line.back() != '}') return false;
    row.routeId = line.substr(first.size(),64);
    row.savedAt = line.substr(timePos,20);
    if (!isValidRouteId(row.routeId) || !validTime(row.savedAt)) return false;
    const std::string header = prefix(row);
    if (line.compare(0,header.size(),header) != 0) return false;
    row.payload = line.substr(header.size(),line.size()-header.size()-1);
    return validPayload(row.payload);
}

struct History {
    std::vector<SavedRoute> rows;
    std::size_t corrupt = 0;
    std::string tail;
};

// Doc duoi khoa theo thu tu file. O(so byte), bo nho O(du lieu hop le).
History readLocked(const fs::path& path) {
    History result;
    if (!fs::exists(path)) return result;
    std::ifstream input(path,std::ios::binary);
    if (!input) throw DataError("open history");
    std::string line;
    while (std::getline(input,line)) {
        if (input.eof()) {
            result.tail = line;
            ++result.corrupt;
            break;
        }
        if (!line.empty() && line.back() == '\r') line.pop_back();
        SavedRoute row;
        if (parseLine(line,row)) result.rows.push_back(std::move(row));
        else ++result.corrupt;
    }
    if (input.bad() || !input.eof()) throw DataError("read history");
    return result;
}

void append(const fs::path& path, const std::string& line) {
    std::ofstream output(path,std::ios::app | std::ios::binary);
    if (!output) throw DataError("open history for append");
    output << line << '\n';
    output.flush();
    output.close();
    if (!output) throw DataError("write history");
}
}

bool isValidRouteId(const std::string& id) noexcept {
    return id.size() == 64 && id.find_first_not_of("0123456789abcdef") == std::string::npos;
}

SaveStatus FakeRouteRepository::save(const SavedRoute& r) {
    if (!isValidRouteId(r.routeId)) throw InvalidInput("route_id");
    if (failNextSave) {
        failNextSave = false;
        return SaveStatus::SaveFailed;
    }
    for (const SavedRoute& row : rows_)
        if (row.routeId == r.routeId)
            return row.payload == r.payload ? SaveStatus::AlreadySaved : SaveStatus::IdConflict;
    rows_.push_back(r);
    return SaveStatus::Saved;
}

JsonRouteRepository::JsonRouteRepository(std::string path) : path_(std::move(path)) {}

SaveStatus JsonRouteRepository::save(const SavedRoute& r) {
    if (!isValidRouteId(r.routeId) || !validTime(r.savedAt) || !validPayload(r.payload))
        throw InvalidInput("invalid history record");
    try {
        FileLock lock(path_ + ".lock");
        const fs::path path = fs::u8path(path_);
        const History history = readLocked(path);
        for (const SavedRoute& row : history.rows) {
            if (row.routeId == r.routeId)
                return row.payload == r.payload ? SaveStatus::AlreadySaved : SaveStatus::IdConflict;
        }
        // Cat duoi do dang chi sau khi luu duoc ban phuc hoi.
        if (!history.tail.empty()) {
            append(fs::u8path(path_ + ".corrupt"),history.tail);
            fs::resize_file(path,fs::file_size(path)-history.tail.size());
        }
        append(path,prefix(r)+r.payload+"}");
        return SaveStatus::Saved;
    } catch (const DataError&) { return SaveStatus::SaveFailed; }
      catch (const fs::filesystem_error&) { return SaveStatus::SaveFailed; }
}

std::vector<SavedRoute> JsonRouteRepository::loadAll() const {
    FileLock lock(path_ + ".lock");
    try {
        History history = readLocked(fs::u8path(path_));
        corrupt_ = history.corrupt;
        return std::move(history.rows);
    } catch (const fs::filesystem_error&) {
        throw DataError("history path");
    }
}

std::size_t JsonRouteRepository::count() const {
    HashMap<std::string,bool> unique;
    for (const SavedRoute& row : loadAll()) unique.insert(row.routeId,true);
    return unique.size();
}
} // namespace sr

