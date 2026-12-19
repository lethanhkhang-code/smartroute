// N4. Moi lan sua tao ban tam, doi quyen so huu khi moi buoc deu thanh cong.
#pragma once
#include "sr/manual/SortedPlaceIndex.h"
#include "sr/HashMap.h"
#include <memory>
namespace sr::manual {
class IndexedCatalog final : public IPlaces {
    struct State {
        DynamicArray<std::optional<Place>> slots;
        HashMap<std::string,std::size_t> byId;
        SortedPlaceIndex byLat;
        HashMap<std::string,bool> retired;
    };
    std::unique_ptr<State> state_ = std::make_unique<State>();
    // Cac buoc nay chi duoc goi tren ban tam chua cong bo.
    void stageAdd(const Place& p);
    bool stageUpdate(const std::string& id, const Place& p);
    bool stageRemove(const std::string& id);
    friend class CatalogAdmin;
public:
    IndexedCatalog() = default;
    IndexedCatalog(const IndexedCatalog& other);
    IndexedCatalog& operator=(const IndexedCatalog& other);
    void restore(const std::vector<Place>& places,const std::vector<std::string>& retired);
    bool retired(const std::string& id) const override { return state_->retired.contains(id); }
    void load(const std::vector<Place>& places);
    const Place* find(const std::string& id) const override;
    PlaceRefs range(Bounds box) const override;
    void add(const Place& place);
    bool update(const std::string& id, const Place& replacement);
    bool remove(const std::string& id);
    bool consistent() const;
    std::size_t size() const noexcept {return state_->byId.size();}
};
}
