#include "sr/manual/CatalogAdmin.h"
namespace sr::manual {
void CatalogAdmin::load(std::string date) {
    auto data=store_.load(date);
    catalog_.restore(data.places,data.retired);
    date_.swap(date);
}
void CatalogAdmin::commit(IndexedCatalog& next,const CatalogData& changes) {
    // Chi cong bo kho moi khi tep da thay thanh cong. swap khong cap phat.
    store_.save(changes);
    catalog_.state_.swap(next.state_);
}
void CatalogAdmin::importInitial(std::string date,const std::vector<Place>& places,bool confirmed) {
    if (!confirmed || catalog_.size()) throw InvalidInput("initial import only");
    auto old=store_.load(date);
    if (!old.places.empty() || !old.retired.empty()) throw InvalidInput("not empty");
    IndexedCatalog next;
    next.load(places);
    commit(next,{date,places,{}});
    date_.swap(date);
}
void CatalogAdmin::add(const Place& p) {
    IndexedCatalog next=catalog_;
    next.stageAdd(p);
    commit(next,{date_,{p},{}});
}
bool CatalogAdmin::update(const std::string& id,const Place& p) {
    IndexedCatalog next=catalog_;
    if (!next.stageUpdate(id,p)) return false;
    commit(next,{date_,{p},{}});
    return true;
}
bool CatalogAdmin::remove(const std::string& id,bool confirmed) {
    if (!confirmed) throw InvalidInput("confirmation required");
    IndexedCatalog next=catalog_;
    if (!next.stageRemove(id)) return false;
    commit(next,{date_,{},{id}});
    return true;
}
void checkImportIds(const IPlaces& local,const std::vector<Place>& incoming) {
    HashMap<std::string,bool> seen;
    for (const auto& p:incoming) {
        const auto* old=local.find(p.id());
        if (local.retired(p.id()) || (old && old->pos()!=p.pos()) || !seen.insert(p.id(),true))
            throw InvalidInput("ID_CONFLICT");
    }
}
}
