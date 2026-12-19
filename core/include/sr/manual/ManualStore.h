// N5. Ban chup doc lap. N1 doc/ghi JSON tai bien.
#pragma once
#include "sr/manual/Types.h"
namespace sr::manual {
struct Snapshot {
    std::string draftId;
    std::uint64_t revision=0;
    std::string sourceRouteId;
    Draft draft;
    std::vector<Place> savedPlaces;
    Report lastReport;
    std::string origin; // Metadata H2 tach khoi gio mo cua
};
struct SaveResult {
    SaveStatus status = SaveStatus::SaveFailed;
    std::uint64_t revision = 0;
};
class ManualStore {
    std::string dir_;
public:
    explicit ManualStore(std::string dir): dir_(std::move(dir)) {}
    std::string allocateId();
    // Kiem revision duoi cung FileLock; tra revision moi (khong tang neu noi dung khong doi).
    SaveResult rename(const std::string& id,std::uint64_t revision,const std::string& title,bool confirmed);
    std::string copy(const std::string& id,std::uint64_t revision,bool confirmed);
    SaveResult save(const Snapshot& snapshot, bool confirmed);
    std::optional<Snapshot> load(const std::string& id) const;
    std::vector<std::string> list() const;
    // Kiem revision duoi cung FileLock truoc khi xoa (lech revision -> IdConflict).
    SaveStatus remove(const std::string& id, std::uint64_t revision, bool confirmed);
};
}
