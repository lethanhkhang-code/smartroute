#include "sr/manual/LoadedLegs.h"
#include "sr/Sorting.h"
#include <algorithm>
#include <functional>
#include <iostream>
#include <limits>
#include <random>

using namespace sr;
using namespace sr::manual;

void check(bool ok, const char* name) {
    if (!ok) throw std::logic_error(name);
    std::cout << "PASS " << name << '\n';
}

void checkHash() {
    HashMap<std::string,int,ConstantHash<std::string>> chain;
    check(chain.insert("A",1) && !chain.insert("A",2) && *chain.find("A")==1, "M11");
    chain.insert("B",2);
    chain.insert("C",3);
    check(chain.maxBucketLength()==3 && *chain.find("C")==3 &&
          *chain.find("B")==2 && *chain.find("A")==1, "M12");
    check(chain.erase("B") && !chain.contains("B") && chain.contains("A") && chain.contains("C"), "M13");
    check(!chain.erase("B") && chain.size()==2, "M14");
    chain.insert("D",4);
    check(chain.erase("D") && chain.erase("A") && *chain.find("C")==3, "head-tail");
    HashMap<std::string,int> table;
    for (int i=0; i<12; ++i) table.insert(std::to_string(i),i);
    check(table.bucketCount()==16 && table.insert("12",12) &&
          table.bucketCount()==32 && table.loadFactor()<=0.75, "M15");
    for (int i=13; i<10000; ++i) table.insert(std::to_string(i),i);
    for (int i=0; i<10000; ++i) {
        const int* value = table.find(std::to_string(i));
        if (!value || *value!=i) throw std::logic_error("M16");
    }
    check(table.size()==10000, "M16");
    table.insertOrAssign("A",7);
    table.insertOrAssign("A",9);
    check(*table.find("A")==9 && table.size()==10001, "M17");
    table = table;
    table = std::move(table);
    check(table.size()==10001 && *table.find("A")==9, "self-assignment");
    table.clear();
    table.clear();
    check(!table.find("A") && table.size()==0, "clear");
    for (std::size_t count : {std::size_t{0}, std::numeric_limits<std::size_t>::max()}) {
        try {
            table.rehash(count);
            throw std::logic_error("invalid capacity");
        } catch (const InvalidInput&) {}
    }
    check(DefaultHash<std::string>{}("hello")==0xa430d84680aabd0bull, "FNV-1a");
}

bool byLat(const PointKey& a, const PointKey& b) {
    return a.lat < b.lat;
}

struct CountHash {
    inline static int calls = 0;
    std::uint64_t operator()(std::int64_t key) const noexcept {
        ++calls;
        return DefaultHash<std::int64_t>{}(key);
    }
};

struct Tracked {
    inline static int live = 0;
    inline static int copiesLeft = -1;
    Tracked() { ++live; }
    Tracked(const Tracked&) {
        if (copiesLeft==0) throw std::bad_alloc();
        if (copiesLeft>0) --copiesLeft;
        ++live;
    }
    ~Tracked() { --live; }
};

void checkLifetime() {
    HashMap<std::int64_t,int,CountHash> index;
    index.insert(0,1);
    index.insertOrAssign(-1,2);
    check(CountHash::calls==2 && DefaultHash<std::int64_t>{}(0)==0xe220a8397b1dcdafULL,
          "SplitMix64 and one hash per insertion without growth");
    {
        HashMap<std::string,Tracked> source, dest;
        for (int i=0; i<20; ++i) source.insert(std::to_string(i),Tracked{});
        dest.insert("old",Tracked{});
        Tracked::copiesLeft=5;
        try {
            dest=source;
            throw std::logic_error("expected copy failure");
        } catch (const std::bad_alloc&) {}
        Tracked::copiesLeft=-1;
        check(Tracked::live==21 && dest.size()==1 && dest.contains("old"),"copy rollback");
        const Tracked* old=source.find("1");
        source.rehash(128);
        check(old && old==source.find("1") && Tracked::live==21,"rehash keeps nodes");
    }
    check(Tracked::live==0,"node destruction");
    HashMap<std::string,int> tiny(1,std::numeric_limits<double>::min());
    try {
        tiny.insert("A",1);
        throw std::logic_error("expected growth overflow");
    } catch (const InvalidInput&) {}
    check(!tiny.contains("A") && tiny.bucketCount()==1,"growth rollback");
}

void checkSort() {
    std::vector<PointKey> points{{5,1,"Z",9},{5,2,"A",4},{2,3,"C",8}};
    mergeSort(points,byLat);
    check(points[0].id=="C" && points[1].id=="Z" && points[2].id=="A" &&
          points[1].lng==1 && points[1].slot==9 && points[2].slot==4, "M18");
    std::vector<int> single;
    mergeSort(single,std::less<int>{});
    single.push_back(5);
    mergeSort(single,std::less<int>{});
    check(single.size()==1 && single[0]==5, "M19");
    for (int n : {10000,100000}) {
        std::vector<int> input;
        for (int i=n; i>0; --i) input.push_back(i);
        std::vector<int> other = input;
        mergeSort(input,std::less<int>{});
        mergeSort(other.data(),other.size(),std::less<int>{});
        mergeSort(other,std::less<int>{});
        if (input!=other || !std::is_sorted(input.begin(),input.end()))
            throw std::logic_error("M20");
        mergeSort(input,std::greater<int>{});
        if (input.front()!=n || input.back()!=1) throw std::logic_error("descending");
    }
    std::cout << "PASS M20\n";
    std::vector<bool> flags{true,false,true,false};
    mergeSort(flags,std::less<bool>{});
    check(flags==std::vector<bool>({false,false,true,true}),"vector bool");
    std::mt19937 random(2502);
    for (std::size_t n=0; n<=257; ++n) {
        std::vector<PointKey> data;
        for (std::size_t i=0; i<n; ++i) {
            data.push_back({double(random()%7),double(i%90),std::to_string(i),n-i});
        }
        auto expected=data;
        auto raw=data;
        std::stable_sort(expected.begin(),expected.end(),byLat);
        mergeSort(data,byLat);
        mergeSort(raw.data(),raw.size(),byLat);
        for (std::size_t i=0; i<n; ++i) {
            for (const PointKey* point : {&data[i],&raw[i]}) {
                const PointKey& ref=expected[i];
                if (point->lat!=ref.lat || point->lng!=ref.lng ||
                    point->id!=ref.id || point->slot!=ref.slot)
                    throw std::logic_error("PointKey oracle");
            }
        }
    }
    std::cout << "PASS stable PointKey oracle 0..257\n";
}

void checkLegs() {
    LoadedLegs legs;
    legs.load({{"A","B",Travel::available(0)}});
    legs.upsert({{"B","C",Travel::noRoute()}});
    check(legs.get("A","B").minutes()==0 && legs.get("B","C").status()==Status::NoRoute,"M78");
    check(legs.get("B","A").status()==Status::Missing,"M79");
    std::vector<LegInput> invalid{{"A","A",Travel::missing()},{"B","START",Travel::missing()},
        {"","B",Travel::missing()},{"A","B\v",Travel::missing()},
        {"A","B",Travel::snapFailed()},{"A","B",Travel::available(1441)}};
    for (const LegInput& bad : invalid) {
        std::vector<LegInput> batch{{"A","B",Travel::available(12)},bad};
        try {
            legs.upsert(batch);
            throw std::logic_error("invalid upsert");
        } catch (const InvalidInput&) {}
        try {
            legs.load(batch);
            throw std::logic_error("invalid load");
        } catch (const InvalidInput&) {}
        if (legs.get("A","B").minutes()!=0 || legs.get("B","C").status()!=Status::NoRoute)
            throw std::logic_error("M80");
    }
    std::cout << "PASS M80\n";
    legs.load({{"A:","B",Travel::available(2)},{"A",":B",Travel::available(3)}});
    check(legs.get("A:","B").minutes()==2 && legs.get("A",":B").minutes()==3 &&
          legs.get("A","B").status()==Status::Missing,"M81");
    legs.load({{"START","B",Travel::missing()},{"START","B",Travel::available(1440)}});
    check(legs.get("START","B").minutes()==1440,"M82");
    legs.upsert({{"A","B",Travel::available(3)},{"B","A",Travel::noRoute()},
                 {"A","B",Travel::available(4)}});
    for (int i=0; i<1000; ++i) legs.upsert({{"B","A",Travel::available(i)}});
    check(legs.get("A","B").minutes()==4 && legs.get("B","A").minutes()==999,
          "repeated directed upserts");
    legs.upsert({{"B","A",Travel::missing()}});
    legs.upsert({});
    check(legs.get("B","A").status()==Status::Missing && legs.get("A","B").minutes()==4,
          "explicit missing");
    legs.load({});
    check(legs.get("A","B").status()==Status::Missing,"empty load");
}

int main() {
    checkHash();
    checkLifetime();
    checkSort();
    checkLegs();
}
