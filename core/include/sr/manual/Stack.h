// N5. LIFO cho lich su Draft. Dinh la phan tu cuoi, chi doc khi khong rong.
// push O(1) khau hao, pop/top O(1) voi Draft gioi han, bo nho O(capacity).
#pragma once
#include "sr/DynamicArray.h"
namespace sr::manual {
template<class T> class Stack {
    DynamicArray<T> data_;
public:
    bool empty() const noexcept {return data_.size()==0;}
    std::size_t size() const noexcept {return data_.size();}
    void push(const T& x){data_.pushBack(x);}
    const T& top() const {
        if(empty()) throw std::out_of_range("empty stack");
        return data_.at(size()-1);
    }
    void pop(){
        if(empty()) throw std::out_of_range("empty stack");
        data_.erase(size()-1);
    }
    void clear() noexcept {data_.clear();}
};
}

