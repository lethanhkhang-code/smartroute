#include "sr/GraphIO.h"
#include "sr/N2Csv.h"
#include <cmath>

namespace sr {
namespace {
double coordinate(const std::string& field) {
    double value = 0;
    const char* end = field.data() + field.size();
    const auto result = std::from_chars(field.data(), end, value, std::chars_format::fixed);
    if (result.ec != std::errc{} || result.ptr != end || !std::isfinite(value))
        throw InvalidInput("invalid coordinate");
    return value;
}

Millimeter lengthInMm(const std::string& field) {
    // Tach phan nguyen de khong mat milimet khi gia tri gan kInfDist.
    const std::size_t dot = field.find('.');
    const Millimeter meters = csv::integer(field.substr(0, dot));
    if (field.front() == '-' || meters > kInfDist / 1000)
        throw InvalidInput("invalid length");
    Millimeter fraction = 0;
    if (dot != std::string::npos) {
        const std::string digits = field.substr(dot + 1);
        if (digits.empty() || digits.find_first_not_of("0123456789") != std::string::npos)
            throw InvalidInput("invalid fraction");
        // Lam tron nhu llround voi chieu dai khong am.
        fraction = csv::integer((digits + "000").substr(0, 3));
        if (digits.size() > 3 && digits[3] >= '5') ++fraction;
    }
    const Millimeter whole = meters * 1000;
    if (fraction >= kInfDist - whole) throw InvalidInput("length overflow");
    return whole + fraction;
}
}

Graph loadGraphCsv(const std::string& nodesPath, const std::string& edgesPath) {
    Graph graph;
    std::vector<std::string> row;
    csv::Reader nodes(nodesPath, "id,lat,lng");
    while (nodes.next(row, 3)) {
        try {
            const Coordinates position(coordinate(row[1]), coordinate(row[2]));
            graph.addVertex(csv::integer(row[0]), position);
        } catch (const InvalidInput& error) {
            nodes.fail(error.what());
        }
    }

    csv::Reader edges(edgesPath, "edge_id,from,to,length_m");
    while (edges.next(row, 4)) {
        try {
            if (csv::integer(row[0]) != graph.getEdgeCount())
                throw InvalidInput("nonconsecutive edge id");
            const auto from = graph.findVertex(csv::integer(row[1]));
            const auto to = graph.findVertex(csv::integer(row[2]));
            if (!from || !to) throw InvalidInput("unknown OSM id");
            graph.addEdge(*from, *to, lengthInMm(row[3]));
        } catch (const InvalidInput& error) {
            edges.fail(error.what());
        }
    }
    return graph;
}
} // namespace sr
