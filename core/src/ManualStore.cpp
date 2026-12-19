#include "N5Snapshot.h"
#include "sr/FileLock.h"
#include "sr/Sorting.h"
#include <functional>
#include <filesystem>
#include <fstream>
#include <charconv>
#include <limits>
#include <cstdio>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace sr::manual {
namespace {
namespace fs = std::filesystem;
using storage::Json;
using Revision = std::uint64_t;

fs::path folder(const std::string& dir) {
    if (dir.empty() || dir.find('\0') != std::string::npos) throw DataError("invalid store path");
    fs::path base = fs::u8path(dir) / "drafts";
    std::error_code error;
    fs::create_directories(base,error);
    if (error) throw DataError("cannot open drafts");
    return base;
}

bool validId(const std::string& id) {
    return id.size() >= 7 && id.size() <= 21 && id.front() == 'D' &&
           id.find_first_not_of("0123456789",1) == std::string::npos &&
           id != "D000000" && (id.size() == 7 || id[1] != '0');
}

fs::path fileOf(const fs::path& dir, const std::string& id) {
    if (!validId(id)) throw InvalidInput("draft id");
    return dir / (id + ".json");
}

std::optional<std::string> readFile(const fs::path& file) {
    std::error_code error;
    bool exists = fs::exists(file,error);
    if (error) throw DataError("cannot check file");
    if (!exists) return std::nullopt;
    std::ifstream in(file,std::ios::binary);
    if (!in) throw DataError("cannot read file");
    std::string line;
    if (!std::getline(in,line) || !in.eof() || in.bad() || line.empty())
        throw DataError("damaged file");
    return line;
}

#ifdef _WIN32
// Tien trinh doc ngoai kho co the tam thoi cam thay tep tren Windows.
// Thu lai toi da 200 ms duoi cung khoa. Khong xoa ban cu khi het han.
bool replaceWindows(const fs::path& temp, const fs::path& file) {
    for (int attempt = 0; attempt <= 10; ++attempt) {
        if (MoveFileExW(temp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            return true;
        const DWORD error = GetLastError();
        if (error != ERROR_SHARING_VIOLATION && error != ERROR_LOCK_VIOLATION &&
            error != ERROR_ACCESS_DENIED) return false;
        if (attempt < 10) Sleep(20);
    }
    return false;
}
#endif

// Tat ca thao tac cung dung mot khoa kho. Khong goi ham public khi da giu khoa.
// Tep tam cung thu muc de thay the mot lan, khong xoa ban cu truoc.
void replaceFile(const fs::path& file, const std::string& text) {
    fs::path temp = file;
    temp += ".tmp";
    std::ofstream out(temp,std::ios::binary | std::ios::trunc);
    if (!out) throw DataError("open temporary file");
    out << text;
    out.flush();
    out.close();
    bool ok = !out.fail();
    if (ok) {
#ifdef _WIN32
        ok = replaceWindows(temp,file);
#else
        ok = std::rename(temp.c_str(),file.c_str()) == 0;
#endif
    }
    if (!ok) {
        std::error_code ignored;
        fs::remove(temp,ignored);
        throw DataError("replace draft");
    }
}

// Bo dem tang truoc khi danh dau ID. Neu mat dien co the nhay so nhung khong tai cap.
std::string allocate(const fs::path& dir) {
    const fs::path counter = dir / "sequence";
    Revision number = 0;
    const auto text = readFile(counter);
    if (text) {
        const char* end = text->data()+text->size();
        const auto parsed = std::from_chars(text->data(),end,number);
        if (parsed.ec != std::errc{} || parsed.ptr != end || !number) throw DataError("bad sequence");
    } else {
        for (const auto& entry : fs::directory_iterator(dir))
            if (entry.path().extension() == ".json") throw DataError("missing sequence");
    }
    if (number == std::numeric_limits<Revision>::max()) throw DataError("ID overflow");
    ++number;
    std::string digits = std::to_string(number);
    if (digits.size() < 6) digits.insert(0,6-digits.size(),'0');
    const std::string id = "D" + digits;
    const fs::path file = fileOf(dir,id);
    if (fs::exists(file)) throw DataError("ID already allocated");
    replaceFile(counter,std::to_string(number));
    replaceFile(file,"{\"reserved\":true}");
    return id;
}

std::optional<Snapshot> readSnapshot(const fs::path& dir, const std::string& id, bool& reserved) {
    const auto line = readFile(fileOf(dir,id));
    reserved = line && *line == "{\"reserved\":true}";
    if (!line || reserved || *line == "{\"deleted\":true}") return std::nullopt;
    try {
        // Chi doc dinh dang noi bo do writeSnapshot tao. Parser giu khoa trung cuoi cung,
        // nen phai doi chieu voi dong goc truoc khi cho phep cap nhat.
        const Json data = Json::parse(*line,storage::limitDepth);
        Snapshot result = storage::decode(data);
        if (data.dump() != *line) throw DataError("noncanonical snapshot: " + id);
        if (result.draftId != id) throw DataError("wrong snapshot id");
        return result;
    } catch (const Json::exception&) {
        throw DataError("invalid snapshot JSON: " + id);
    } catch (const InvalidInput&) {
        throw DataError("invalid snapshot data: " + id);
    }
}

SaveResult writeSnapshot(const fs::path& dir, Snapshot& s) {
    if (s.revision == std::numeric_limits<Revision>::max()) throw DataError("revision overflow");
    ++s.revision;
    const Json data = storage::encode(s);
    storage::decode(data);
    replaceFile(fileOf(dir,s.draftId),data.dump());
    return {SaveStatus::Saved,s.revision};
}
}

std::string ManualStore::allocateId() {
    const auto dir = folder(dir_);
    FileLock lock((dir/"store.lock").u8string());
    return allocate(dir);
}

SaveResult ManualStore::save(const Snapshot& snapshot, bool confirmed) {
    if (!confirmed) return {};
    try {
        const auto dir = folder(dir_);
        FileLock lock((dir/"store.lock").u8string());
        bool reserved = false;
        const auto old = readSnapshot(dir,snapshot.draftId,reserved);
        Snapshot next = snapshot;
        if (!old) {
            if (!reserved || next.revision != 0) return {SaveStatus::IdConflict,0};
            return writeSnapshot(dir,next);
        }
        Revision current = old->revision;
        bool retry = next.revision == current-1;
        if (next.revision != current && !retry) return {SaveStatus::IdConflict,current};
        // So noi dung o cung revision. Chi cho phep gui lai ngay lan vua luu.
        next.revision = current;
        if (storage::encode(next).dump() == storage::encode(*old).dump())
            return {SaveStatus::AlreadySaved,current};
        if (retry) return {SaveStatus::IdConflict,current};
        return writeSnapshot(dir,next);
    } catch (const DataError&) { return {}; }
      catch (const Json::exception&) { return {}; }
}

std::optional<Snapshot> ManualStore::load(const std::string& id) const {
    const auto dir = folder(dir_);
    FileLock lock((dir/"store.lock").u8string());
    bool reserved = false;
    return readSnapshot(dir,id,reserved);
}

std::vector<std::string> ManualStore::list() const {
    const auto dir = folder(dir_);
    FileLock lock((dir/"store.lock").u8string());
    std::vector<std::string> ids;
    for (const auto& entry : fs::directory_iterator(dir)) {
        const std::string id = entry.path().stem().u8string();
        if (entry.path().extension() != ".json" || !validId(id)) continue;
        bool reserved = false;
        if (readSnapshot(dir,id,reserved)) ids.push_back(id);
    }
    // Thu tu duyet thu muc phu thuoc he dieu hanh. Hop dong yeu cau thu tu tu dien.
    mergeSort(ids,std::less<std::string>{});
    return ids;
}

SaveResult ManualStore::rename(const std::string& id, Revision revision,
                               const std::string& title, bool confirmed) {
    if (!confirmed) return {};
    try {
        const auto dir = folder(dir_);
        FileLock lock((dir/"store.lock").u8string());
        bool reserved = false;
        auto old = readSnapshot(dir,id,reserved);
        if (!old) return {SaveStatus::IdConflict,0};
        if (old->revision != revision) return {SaveStatus::IdConflict,old->revision};
        if (old->draft.trip.title == title) return {SaveStatus::AlreadySaved,revision};
        old->draft.trip.title = title;
        return writeSnapshot(dir,*old);
    } catch (const DataError&) { return {}; }
      catch (const Json::exception&) { return {}; }
}

std::string ManualStore::copy(const std::string& id, Revision revision, bool confirmed) {
    if (!confirmed) return {};
    const auto dir = folder(dir_);
    FileLock lock((dir/"store.lock").u8string());
    bool reserved = false;
    auto next = readSnapshot(dir,id,reserved);
    if (!next || next->revision != revision) throw InvalidInput("ID_CONFLICT");
    next->draftId = allocate(dir);
    next->revision = 0;
    writeSnapshot(dir,*next);
    return next->draftId;
}

SaveStatus ManualStore::remove(const std::string& id, Revision revision, bool confirmed) {
    if (!confirmed) return SaveStatus::SaveFailed;
    try {
        const auto dir = folder(dir_);
        FileLock lock((dir/"store.lock").u8string());
        bool reserved = false;
        auto old = readSnapshot(dir,id,reserved);
        if (!old || old->revision != revision) return SaveStatus::IdConflict;
        // Chi giu dau vet da xoa, khong luu noi dung nhap.
        replaceFile(fileOf(dir,id),"{\"deleted\":true}");
        return SaveStatus::Saved;
    } catch (const DataError&) { return SaveStatus::SaveFailed; }
}
} // namespace sr::manual
