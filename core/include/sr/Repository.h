// SmartRoute V2.3 - Repository.h
// Owner: N5. JsonRouteRepository la NOI DUY NHAT ghi history.jsonl.
#pragma once
#include <string>
#include <vector>
#include "sr/Common.h"

namespace sr {

// Mot dong history.jsonl (UTF-8, ket thuc '\n'), CHINH XAC dang:
// {"v":1,"route_id":"<64 hex thuong>","saved_at":"<ISO UTC, vd 2026-12-15T03:00:00Z>","payload":<payload>}
// <payload> = JSON chuan hoa do Gateway tao (sort_keys, separators (",",":"), ensure_ascii=False),
// ghi NGUYEN VAN, khong parse lai. So trung noi dung = so sanh chuoi payload.
struct SavedRoute {
    std::string routeId;
    std::string savedAt;
    std::string payload;
};

class IRouteRepository {
public:
    virtual ~IRouteRepository() = default;
    // Saved | AlreadySaved (cung ID, cung payload) | IdConflict (cung ID, khac payload) | SaveFailed (loi I/O).
    // Khong nem ngoai le cho loi I/O, KE CA khong mo/khoa duoc tep (bat DataError cua FileLock) -> SaveFailed.
    // routeId sai dinh dang -> InvalidInput.
    virtual SaveStatus save(const SavedRoute& r) = 0;
    // Chi cac dong hop le; dong hong bi bo qua va dem vao corruptLines().
    virtual std::vector<SavedRoute> loadAll() const = 0;
    virtual std::size_t count() const = 0;           // so route_id hop le KHAC NHAU
    virtual std::size_t corruptLines() const = 0;    // tu lan loadAll/count gan nhat
};

// Ghi that. Khoa lien tien trinh FileLock(historyPath + ".lock") giu tu TRUOC khi doc ID den SAU khi
// ghi + flush + dong. Doc cung lay khoa. Dong cuoi ghi do (khong co '\n') duoc chuyen sang
// "<history>.corrupt" truoc khi noi them. Duong dan nen la tuyet doi.
class JsonRouteRepository final : public IRouteRepository {
public:
    explicit JsonRouteRepository(std::string historyPath);
    SaveStatus save(const SavedRoute& r) override;
    std::vector<SavedRoute> loadAll() const override;
    std::size_t count() const override;
    std::size_t corruptLines() const override { return corrupt_; }

private:
    std::string path_;
    mutable std::size_t corrupt_ = 0;
};

// Trong RAM, cung hop dong (test va che do OOP).
class FakeRouteRepository final : public IRouteRepository {
public:
    SaveStatus save(const SavedRoute& r) override;
    std::vector<SavedRoute> loadAll() const override { return rows_; }
    std::size_t count() const override { return rows_.size(); }
    std::size_t corruptLines() const override { return 0; }
    bool failNextSave = false;  // test: mo phong loi ghi -> SaveFailed

private:
    std::vector<SavedRoute> rows_;
};

// true neu s la dung 64 ky tu [0-9a-f].
bool isValidRouteId(const std::string& s) noexcept;

}  // namespace sr
