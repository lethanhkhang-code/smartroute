#include "TestKit.h"
#include "sr/Geo.h"
#include "sr/GraphIO.h"
#include "sr/Snapper.h"
#include "sr/PriceCatalog.h"
#include <fstream>
#include "N2CsvFiles.h"

using namespace sr;

// Chi dung trong test: moi do vi do ung voi 10 met, cung kinh do.
double sr::haversineMeters(const Coordinates& a, const Coordinates& b) noexcept {
    return std::abs(a.lat() - b.lat()) * 10;
}

namespace {
std::string fixtures;
const Coordinates origin(0,0);
std::string nodes, edges, prices, missing;
const std::string nodeHeader = "id,lat,lng\n";
const std::string edgeHeader = "edge_id,from,to,length_m\n";
const std::string priceHeader = "place_id,service,min,expected,max,source,checked_on\n";

void writeFile(const std::string& path, const std::string& content) {
    std::ofstream file(path, std::ios::binary);
    file << content;
    file.close();
    CHECK(file.good());
}

TEST("N2", "Graph: huong, khuyen, canh song song va chi so bien") {
    Graph graph;
    graph.addVertex(7000000000LL, origin);
    graph.addVertex(2, Coordinates(1,1));
    graph.addEdge(0,1,18000);
    CHECK(graph.getNeighbors(1).empty());
    graph.addEdge(0,1,5000);
    graph.addEdge(1,1,0);
    CHECK(graph.getNeighbors(0)[1].id==1 && graph.edge(2).weight==0);
    CHECK(graph.inDegree(1)==3 && graph.outDegree(1)==1);
    CHECK(graph.osmId(0)==7000000000LL && graph.position(0)==origin);
    CHECK_THROWS(graph.edge(-1), InvalidInput);
    CHECK_THROWS(graph.getNeighbors(2), InvalidInput);
    CHECK_THROWS(graph.inDegree(-1), InvalidInput);
    CHECK_THROWS(graph.position(2), InvalidInput);
    CHECK_THROWS(graph.osmId(2), InvalidInput);
    CHECK_THROWS(graph.addEdge(0,1,kInfDist), InvalidInput);
    CHECK(graph.getEdgeCount()==3);
}

TEST("N2", "GraphIO: small, medium, prices") {
    for (const std::string& size : {std::string("small"),std::string("medium")}) {
        const std::string dir = fixtures + "/" + size;
        const Graph g = loadGraphCsv(dir+"/nodes.csv", dir+"/edges.csv");
        int n = size=="small" ? 6 : 120;
        CHECK(g.getVertexCount()==n && g.getEdgeCount()==2*n-1);
        CHECK(g.edge(0).weight==30000 && g.edge(2*n-2).weight==70000);
    }
    PriceCatalog catalog = PriceCatalog::loadCsv(fixtures+"/prices.csv");
    CHECK(catalog.size()==2 && catalog.find("SIM00")->price.expected==50000);
}

TEST("N2", "GraphIO: mm, gioi han int64, dong trong") {
    writeFile(nodes,nodeHeader+"1,90,-180\n");
    writeFile(edges,edgeHeader+"\n0,1,1,0.0005\n1,1,1,9223372036854775.806\n");
    Graph graph = loadGraphCsv(nodes,edges);
    CHECK(graph.edge(0).weight==1 && graph.edge(1).weight==kInfDist-1);
    for (const char* row : {"0,1,1,9223372036854775.807","1,1,1,10","0,1,1,NaN",
                            "0,1,1,-1","0,1,1,inf","0,1,1,1x","0,1,1,10,","0,1,2,1"}) {
        writeFile(edges,edgeHeader+"\n"+row);
        try {
            loadGraphCsv(nodes,edges);
            CHECK(false);
        } catch (const DataError& error) {
            CHECK(std::string(error.what()).find(edges+":3:")==0);
        }
    }
}

TEST("N2", "GraphIO: dinh trung, toa do sai, thieu tep") {
    writeFile(edges,edgeHeader);
    for (const char* row : {"1,0,0\n1,1,1","2,91,0","2,0,181","2,nan,1","2,0,","1x,0,0"}) {
        writeFile(nodes,nodeHeader+row);
        CHECK_THROWS(loadGraphCsv(nodes,edges),DataError);
    }
    writeFile(nodes,"id,x,y\n");
    CHECK_THROWS(loadGraphCsv(nodes,edges),DataError);
    CHECK_THROWS(loadGraphCsv(missing,edges),DataError);
}

TEST("N2", "CSV: Ctrl-Z, ma UTF-8 sai, BOM va CRLF") {
    writeFile(nodes,nodeHeader+"1,0,0\n\x1a" "2,1,1\n");
    writeFile(edges,edgeHeader);
    CHECK_THROWS(loadGraphCsv(nodes,edges),DataError);
    for (const char* invalid : {"\xff","\xc0\x80","\xe0\x80\x80","\xed\xa0\x80","\xf4\x90\x80\x80","\xe2\x82"}) {
        writeFile(prices,priceHeader+"A,"+invalid+",1,1,1,VERIFIED,2026-01-01\n");
        CHECK_THROWS(PriceCatalog::loadCsv(prices),DataError);
    }
    writeFile(prices,"\xef\xbb\xbf"+priceHeader+"A,\"Vé \"\"A\"\"\",1,1,1,VERIFIED,2026-01-01\r\n");
    PriceCatalog catalog = PriceCatalog::loadCsv(prices);
    CHECK(catalog.find("A") && catalog.find("A")->service=="Vé \"A\"");
}

TEST("N2", "Graph: sao chep doc lap, tu gan va tai su dung") {
    Graph g;
    g.addVertex(12,origin);
    g.addEdge(0,0,7);
    Graph copy;
    copy = g;
    copy.addVertex(13,origin);
    CHECK(!g.findVertex(13) && copy.findVertex(13)==1);
    g = std::move(g);
    CHECK(g.getVertexCount()==1 && g.findVertex(12)==0 && g.edge(0).weight==7);
    Graph moved(std::move(g));
    CHECK(moved.findVertex(12)==0 && moved.inDegree(0)==1);
    CHECK(g.addVertex(15,origin)==0 && !g.findVertex(12));
    CHECK_THROWS(copy.addVertex(13,origin),InvalidInput);
    CHECK(copy.getVertexCount()==2 && copy.getEdgeCount()==1);
}

TEST("N2", "Snapper fixture: k=3 va k=5, hoa, nguong 150 m") {
    Graph graph;
    CHECK(Snapper(graph).snap(origin).reason=="EMPTY_GRAPH");
    for (int i=0; i<3; ++i) graph.addVertex(i,Coordinates(i,0));
    graph.addVertex(3,Coordinates(15,0));
    graph.addVertex(4,Coordinates(-15,0));
    graph.addEdge(3,4,1000);
    graph.addEdge(4,3,1000);
    Snapper three(graph,{3,150});
    Snapper five(graph,{5,150});
    CHECK(three.snap(origin).reason=="NO_USABLE_VERTEX");
    const SnapResult result = five.snap(origin);
    CHECK(result.ok && result.vertex==3 && result.connector==150000);
    CHECK(five.snap(Coordinates(31,0)).reason=="NO_VERTEX_IN_RANGE");
    CHECK_THROWS(Snapper(graph, SnapOptions{2,150}),InvalidInput);
    CHECK_THROWS(Snapper(graph, SnapOptions{5,0}),InvalidInput);
}

TEST("N2", "Snapper fixture: bo qua nut chi co canh ra hoac vao") {
    Graph graph;
    for (int i=0; i<3; ++i) graph.addVertex(i,Coordinates(i,0));
    graph.addEdge(0,2,3000);
    graph.addEdge(2,1,1000);
    CHECK(Snapper(graph).snap(origin).vertex==2);
}

TEST("N2", "Ngay nhuan va ngay truoc 1970") {
    CHECK(daysFromIso("1969-12-31")==-1);
    CHECK(daysFromIso("2000-03-01")-daysFromIso("2000-02-28")==2);
    for (const char* date : {"1900-02-29","2026-04-31","0000-01-01","2026-1-01","2026-00-01"})
        CHECK_THROWS(daysFromIso(date),InvalidInput);
}

TEST("N2", "T28: trung bucket, 0/90/91 ngay va ngay tuong lai") {
    PriceCatalog catalog;
    DefaultHash<std::string> hash;
    CHECK(hash("A")%16 == hash("Q")%16);
    catalog.put("A",{"Ve",{50000,50000,50000,Source::Verified,"2026-09-16"}});
    catalog.put("Q",{"Ve",{0,0,0,Source::Verified,"2026-09-16"}});
    CHECK(catalog.find("Q")->price.expected==0);
    CHECK(catalog.resolve("A",{},"2026-09-16")->expected==50000);
    CHECK(catalog.resolve("A",{},"2026-12-15")->source==Source::Verified);
    CHECK(catalog.resolve("A",{},"2026-12-16")->source==Source::CategoryEstimate);
    CHECK(!catalog.resolve("Q",{},"2026-12-16"));
    CHECK(!catalog.resolve("A",{},"2026-09-15"));
    CHECK(catalog.find("A")->price.checkedOn=="2026-09-16");
}

TEST("N2", "Price CSV: trung ID, cot co dau phay, du lieu sai") {
    writeFile(prices,priceHeader+"A,Ve,0,0,0,VERIFIED,2026-01-01\n"
                "A,\"Ve, lon\",10,11,12,VERIFIED,2026-01-02\n");
    PriceCatalog catalog = PriceCatalog::loadCsv(prices);
    CHECK(catalog.size()==1 && catalog.find("A")->service=="Ve, lon");
    CHECK(catalog.find("A")->price.expected==11);
    for (const char* row : {"A,Ve,1,0,2,VERIFIED,2026-01-01","A,Ve,0,0,0,GOOGLE_LEVEL,2026-01-01",
            "A,Ve,0,0,0,VERIFIED,","A,Ve,1,1,1,UNKNOWN,2026-01-01","START,Ve,1,1,1,VERIFIED,2026-01-01",
            "A,Ve,1,1,1.5,VERIFIED,2026-01-01","A,Ve,0,0,0,VERIFIED,2026-02-29"}) {
        writeFile(prices,priceHeader+row);
        CHECK_THROWS(PriceCatalog::loadCsv(prices),DataError);
    }
}
}

int main(int argc,char** argv) {
    if (argc!=2) return 2;
    fixtures=argv[1];
    N2CsvFiles files;
    nodes = files.path("sr_test_nodes.csv");
    edges = files.path("sr_test_edges.csv");
    prices = files.path("n2_test_prices.csv");
    missing = files.path("missing.csv");
    return tk::runAll(1,argv);
}
