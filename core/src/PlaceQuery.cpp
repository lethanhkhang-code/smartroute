#include "sr/manual/PlaceQuery.h"
#include "sr/manual/TextNormalizer.h"
namespace sr::manual {
PlaceRefs filterPlaces(const IPlaces& places, const PlaceFilter& f, const Draft* selected) {
    f.box.validate();
    if (f.excludeSelected && (!selected || selected->count>kCapacity))
        throw InvalidInput("selected");
    if (f.tag && *f.tag > Tag::Checkin) throw InvalidInput("tag");
    auto items = places.range(f.box);

    const auto text = f.text.empty() ? std::string{} : searchKey(f.text);
    std::size_t kept=0;
    for (auto p : items) {
        if (!p) throw DataError("null Place reference");
        if (!f.box.contains(p->pos())) continue;
        if (f.tag && !p->has(*f.tag)) continue;
        if (!text.empty() && searchKey(p->name()).find(text)==std::string::npos) continue;
        bool skip=false;
        if (f.excludeSelected) {
            for (std::size_t i=0; i<selected->count; ++i)
                if (selected->stops[i].id==p->id()) { skip=true; break; }
        }
        if (!skip) items[kept++]=p;
    }
    items.resize(kept);
    return items;
}
PlacePage selectPlaces(const IPlaces& places,const PlaceFilter& f,const Draft* selected) {
    if (!f.page) throw InvalidInput("page");
    auto items=filterPlaces(places,f,selected);
    PlacePage out{{},items.size(),f.page};
    if (f.page-1 > items.size()/kPageSize) return out;
    for (auto i=(f.page-1)*kPageSize; i<items.size() && out.items.size()<kPageSize; ++i)
        out.items.push_back(items[i]);
    return out;
}
}
