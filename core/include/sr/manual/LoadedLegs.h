// N2. Chi tra cap co huong da duoc cap.
#pragma once
#include "sr/manual/Types.h"
#include "sr/HashMap.h"
namespace sr::manual {
class LoadedLegs final : public ILegs {
    HashMap<std::string,Travel> rows_;
    static std::string key(const std::string&,const std::string&);
public:
    void load(std::vector<LegInput> rows);
    void upsert(const std::vector<LegInput>& rows);
    Travel get(const std::string&,const std::string&) const override;
    void invalidate(const std::string& id);
    void clear() noexcept { rows_.clear(); }
};
}
