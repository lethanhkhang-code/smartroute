// SmartRoute V2.3 - GraphIO.h
// Owner: N2. Doc du lieu OSM da xuat boi tools/export_osm.py (dinh dang chot trong CONTRACT.md muc 5).
#pragma once
#include <string>
#include "sr/Graph.h"

namespace sr {

// nodes.csv:  header "id,lat,lng"                  id = OSM node id (int64), lat/lng thap phan
// edges.csv:  header "edge_id,from,to,length_m"    from/to = OSM node id, length_m >= 0 thap phan
// Moi dong edges.csv la MOT cung co huong (duong hai chieu da duoc xuat thanh hai dong).
// Trong so = llround(length_m * 1000) Millimeter.
// edge_id lien tiep tu 0 theo dong du lieu. ID sai, do dai khong huu han hoac >= kInfDist sau doi mm -> DataError.
// Dong rong bo qua. Moi loi (thieu tep, sai header, so khong doc duoc, from/to khong co trong nodes,
// id nut trung, length_m < 0) -> DataError voi thong diep "<ten tep>:<so dong>: <ly do>".
Graph loadGraphCsv(const std::string& nodesPath, const std::string& edgesPath);

}  // namespace sr
