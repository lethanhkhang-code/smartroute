// Uoc luong khi mat ket noi: 4 lang gieng gan nhat theo khoang cach dia ly.
// Chi so dinh theo thu tu dau vao, khong dung ID cua dich vu lam chi so mang.
#include "sr/Algorithms.h"
#include "sr/Geo.h"
#include "sr/Sorting.h"
#include "sr/manual/SortedPlaceIndex.h"
#include <nlohmann/json.hpp>
#include <iostream>
#include <cmath>

int main() {
    using namespace sr;
    using namespace sr::manual;
    using J=nlohmann::json;
    try {
        J input=J::parse(std::cin);
        const auto& nodes=input.at("nodes");
        if (nodes.empty() || nodes.size()>256) throw InvalidInput("node count");
        Graph graph;
        std::vector<PointKey> keys;
        for (const auto& n:nodes) {
            Coordinates pos(n.at("lat"), n.at("lng"));
            const auto i=keys.size();
            graph.addVertex(i+1,pos);
            keys.push_back({pos.lat(),pos.lng(),n.at("id"),i});
        }
        SortedPlaceIndex index;
        index.build(keys.data(),keys.size());
        const auto all=index.range({-90,-180,90,180});
        using Neighbor=std::pair<Millimeter,VertexId>;
        for (int i=0;i<graph.getVertexCount();++i) {
            std::vector<Neighbor> near;
            for (auto j:all) if (static_cast<int>(j)!=i) {
                const auto mm=std::llround(haversineMeters(graph.position(i),graph.position(j))*1000);
                near.emplace_back(mm,j);
            }
            mergeSort(near,[](const Neighbor& a,const Neighbor& b){return a<b;});
            for (std::size_t k=0;k<near.size() && k<4;++k)
                graph.addEdge(i,near[k].second,near[k].first);
        }
        const double speed=input.value("speed",25.0);
        if (speed<1 || speed>150) throw InvalidInput("speed");
        J edges=J::array();
        for (int i=0;i<graph.getVertexCount();++i) {
            const auto paths=dijkstra(graph,i);
            for (int j=0;j<graph.getVertexCount();++j) if (i!=j) {
                J e={{"from",keys[i].id},{"to",keys[j].id},{"status","MISSING"}};
                if (paths.dist[j]!=kInfDist) {
                    e["status"]="OK";
                    e["minutes"]=std::max(1,static_cast<int>(std::ceil(paths.dist[j]*60.0/(speed*1e6))));
                }
                edges.push_back(e);
            }
        }
        std::cout<<edges.dump()<<'\n';
    } catch (const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
