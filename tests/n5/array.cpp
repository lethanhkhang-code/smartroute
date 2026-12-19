#include "sr/manual/Stack.h"
#include <cassert>
#include <limits>
#include <random>
#include <vector>
#include "sr/manual/Types.h"
using namespace sr;
struct Item {
    inline static int live = 0;
    inline static bool fail = false;
    Item(){ ++live; }
    ~Item(){ --live; }
    Item& operator=(const Item&) {
        if (fail) throw std::bad_alloc();
        return *this;
    }
};
// vector chi la doi chung trong test. So tung phan tu sau moi thao tac.
void compareRandom() {
    std::mt19937 random(250517);
    DynamicArray<int> actual;
    std::vector<int> expected;
    for (int step = 0; step < 50000; ++step) {
        const std::size_t n = expected.size();
        unsigned action = random() % 8;
        if (!n) action = 0;
        if (n >= 128) action = 2;
        const int value = static_cast<int>(random() % 100000);
        const std::size_t index = random() % (n + 1);
        if (action == 0) {
            actual.pushBack(value);
            expected.push_back(value);
        } else if (action == 1) {
            const std::size_t source = random() % n;
            const int saved = expected[source];
            actual.insert(index,actual.at(source));
            expected.insert(expected.begin()+index,saved);
        } else if (action == 2 || action == 3) {
            const std::size_t pos = random() % n;
            actual.erase(pos);
            expected.erase(expected.begin()+pos);
        } else if (action == 4) {
            actual.reserve(index+10);
        } else if (action == 5) {
            DynamicArray<int> copy;
            copy = actual;
            copy.at(0) = value;
            assert(actual.at(0) == expected[0]);
            DynamicArray<int> moved(std::move(copy));
            assert(!copy.data() && moved.at(0) == value);
            actual = std::move(moved);
            expected[0] = value;
        } else if (action == 6) {
            actual.insert(index,value);
            expected.insert(expected.begin()+index,value);
        } else {
            actual = std::move(actual);
        }
        assert(actual.size() == expected.size() && actual.size() <= actual.capacity());
        for (std::size_t i = 0; i < expected.size(); ++i) assert(actual.at(i) == expected[i]);
    }
}

void typedCopies() {
    DynamicArray<std::string> names;
    names.pushBack(std::string(120,'x'));
    names.pushBack(names.at(0));
    names.at(1)[0]='y';
    assert(names.at(0)[0]=='x');
    DynamicArray<manual::PointKey> keys;
    keys.pushBack({10,106,"Cafe",3});
    keys.insert(0,keys.at(0));
    keys.at(0).id="B";
    assert(keys.at(1).id=="Cafe" && keys.at(1).slot==3);
    DynamicArray<std::optional<Place>> slots;
    slots.pushBack(Place("P","Cafe",{10,106},tagBit(Tag::Cafe),4.5,5,
                         std::nullopt,Hours::Unknown,{}));
    slots.pushBack(std::nullopt);
    DynamicArray<std::optional<Place>> other(slots);
    slots.clear();
    assert(!other.at(1) && other.at(0)->name()=="Cafe");
    DynamicArray<int> big;
    manual::Stack<int> stack;
    for (int i=0;i<100000;++i) {
        big.pushBack(i);
        stack.push(i);
    }
    manual::Stack<int> copy=stack;
    for (int i=99999;i>=0;--i) {
        assert(stack.top()==i && big.at(i)==i);
        stack.pop();
    }
    assert(stack.empty() && copy.size()==100000 && copy.top()==99999);
}

int main() {
    compareRandom();
    typedCopies();
    DynamicArray<int> a;
    a.pushBack(1);
    a.insert(0,a.at(0));
    assert(a.size()==2 && a.at(1)==1);
    a.clear();
    try { a.erase(0); assert(false); } catch(const std::out_of_range&) {}
    try { a.insert(1,0); assert(false); } catch(const std::out_of_range&) {}
    for(int i=0;i<64;++i) a.pushBack(i);
    a.pushBack(a.at(0));
    assert(a.at(64)==0);
    a.insert(0,a.at(22));
    assert(a.at(0)==22 && a.at(23)==22);
    a.erase(0);
    DynamicArray<int> b=a;
    b.at(0)=9;
    assert(a.at(0)==0);
    a=a;
    a.reserve(2);
    assert(a.capacity()==128);
    b=std::move(a);
    assert(a.size()==0 && b.size()==65);
    a.pushBack(3);
    a.clear();
    assert(!a.data() && !a.capacity());
    try { a.at(0); assert(false); } catch(const std::out_of_range&) {}
    try { a.reserve(std::numeric_limits<std::size_t>::max()); assert(false); }
    catch(const std::length_error&) {}
    {
        DynamicArray<Item> items;
        items.pushBack(Item{});
        Item::fail=true;
        try { DynamicArray<Item> copy(items); assert(false); } catch(const std::bad_alloc&) {}
        assert(items.size()==1);
    }
    assert(Item::live==0);
    manual::Stack<int> s;
    try { s.top(); assert(false); } catch(const std::out_of_range&) {}
    try { s.pop(); assert(false); } catch(const std::out_of_range&) {}
    s.push(10);
    s.push(20);
    assert(s.top()==20);
    s.pop();
    assert(s.top()==10);
    s.clear();
    assert(s.empty());
}
