// Giu chi muc trong RAM giua cac lan keo va thu phong ban do.
#include "sr/manual/SortedPlaceIndex.h"
#include <nlohmann/json.hpp>
#include <iostream>
using namespace sr::manual;
using Json = nlohmann::json;

int main() {
    SortedPlaceIndex index;
    std::string line;
    while (std::getline(std::cin, line)) {
        try {
            const auto q = Json::parse(line);
            if (q.contains("points")) {
                std::vector<PointKey> points;
                for (const auto& p : q.at("points"))
                    points.push_back({p.at(0),p.at(1),p.at(2),points.size()});
                index.build(points.data(), points.size());
            }
            const auto& b = q.at("bounds");
            const auto slots = index.range({b.at(0),b.at(1),b.at(2),b.at(3)});
            std::cout << Json(slots).dump() << std::endl;
        } catch (const std::exception&) {
            std::cout << "null" << std::endl;
        }
    }
}
