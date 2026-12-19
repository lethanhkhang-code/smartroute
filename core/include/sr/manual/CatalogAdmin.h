// N4. N1 truyen kho va tep dang song trong Session.
#pragma once
#include "sr/manual/IndexedCatalog.h"
#include "sr/manual/CatalogStore.h"
namespace sr::manual {
class CatalogAdmin {
    IndexedCatalog& catalog_;
    CatalogStore& store_;
    std::string& date_;
    void commit(IndexedCatalog& next, const CatalogData& changes);
public:
    CatalogAdmin(IndexedCatalog& c, CatalogStore& s, std::string& date)
        : catalog_(c), store_(s), date_(date) {}
    void load(std::string date);
    void importInitial(std::string date, const std::vector<Place>& places, bool confirmed);
    void add(const Place& p);
    bool update(const std::string& id, const Place& p);
    bool remove(const std::string& id, bool confirmed);
};
void checkImportIds(const IPlaces& local, const std::vector<Place>& incoming);
}
