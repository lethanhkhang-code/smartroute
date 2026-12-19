#include "sr/manual/SortedPlaceIndex.h"
#include <cassert>
using namespace sr::manual;
int main(){
 SortedPlaceIndex ix;
 PointKey k[]={{10,106,"Z",9},{10,107,"A",7},{9,106,"C",2}};
 ix.build(k,3);
 Bounds box{9,106,10,107};
 assert((ix.range(box)==std::vector<std::size_t>{2,7,9}));
 assert(ix.lower(10)==1 && ix.upper(10)==3);
 ix.insert({10,106,"B",4});
 assert((ix.range(box)==std::vector<std::size_t>{2,7,4,9}));
 assert(ix.erase(10,"A") && !ix.erase(10,"A"));
 assert((ix.range(box)==std::vector<std::size_t>{2,4,9}));
 ix.build(nullptr,0);assert(ix.size()==0);
}
