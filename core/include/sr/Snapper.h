// SmartRoute V2.3 - Snapper.h
// Owner: N2. Gan mot toa do vao nut mang duong bang Haversine + mergeSort + KNN. HOP DONG N2 -> N3.
#pragma once
#include <string>
#include "sr/Common.h"
#include "sr/Coordinates.h"
#include "sr/Graph.h"

namespace sr {

struct SnapOptions {
    int k = 5;                          // so nut gan nhat xet, 3..5 (ngoai -> InvalidInput)
    double maxConnectorMeters = 150.0;  // doan noi toi da tu toa do den nut
};

struct SnapResult {
    bool ok = false;
    VertexId vertex = kNoVertex;        // nut da chon (dung cho CA DEN VA DI)
    Millimeter connector = 0;           // llround(haversine * 1000)
    std::string reason;                 // khi !ok: "NO_VERTEX_IN_RANGE" | "NO_USABLE_VERTEX" | "EMPTY_GRAPH"
};

class Snapper {
public:
    // Giu tham chieu graph: graph phai song lau hon Snapper.
    Snapper(const Graph& g, SnapOptions opt = {});
    // Thuat toan chot:
    //  1. Tinh haversine tu p den MOI dinh -> vector<(Millimeter, VertexId)>.
    //  2. mergeSort on dinh theo (khoang cach, VertexId).
    //  3. Xet min(k, V) phan tu dau theo thu tu: bo qua neu connector > maxConnectorMeters
    //     hoac inDegree == 0 hoac outDegree == 0. Chon phan tu dau tien con lai.
    //  4. Khong co -> ok = false (GraphTravelProvider tra Status::SnapFailed). reason:
    //     V == 0 -> "EMPTY_GRAPH"; nut GAN NHAT da > maxConnectorMeters -> "NO_VERTEX_IN_RANGE";
    //     con lai (co nut trong tam nhung deu khong dung duoc) -> "NO_USABLE_VERTEX".
    // O(V log V) moi diem; P <= 16 diem -> O(P V log V).
    SnapResult snap(const Coordinates& p) const;
    const SnapOptions& options() const noexcept { return opt_; }

private:
    const Graph& g_;
    SnapOptions opt_;
};

}  // namespace sr
