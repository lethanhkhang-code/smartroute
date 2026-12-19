#pragma once
#include "sr/Common.h"
#include <limits>
#include <memory>
#include <utility>

namespace sr {
// N5. Mang lien tuc de truy cap slot O(1). T khoi tao mac dinh va gan copy duoc.
// So phan tu dang dung khong vuot suc chua. Chi mang nay so huu items_.
// Tang gap doi de pushBack O(1) khau hao. Bo nho O(capacity).
template<class T>
class DynamicArray {
    T* items_ = nullptr;
    std::size_t size_ = 0;
    std::size_t capacity_ = 0;

    void checkIndex(std::size_t i) const {
        if (i >= size_) throw std::out_of_range("array index");
    }

    void grow() {
        const std::size_t limit = std::numeric_limits<std::size_t>::max() / sizeof(T);
        if (capacity_ > limit / 2) throw std::length_error("array too large");
        reserve(capacity_ == 0 ? 1 : capacity_ * 2);
    }

public:
    DynamicArray() = default;
    ~DynamicArray() { clear(); }

    DynamicArray(const DynamicArray& other) {
        // Sao chep sau. Neu gan T loi, mang tam tu huy.
        if (other.capacity_ == 0) return;
        std::unique_ptr<T[]> copy(new T[other.capacity_]{});
        for (std::size_t i = 0; i < other.size_; ++i) copy[i] = other.items_[i];
        items_ = copy.release();
        size_ = other.size_;
        capacity_ = other.capacity_;
    }

    DynamicArray& operator=(const DynamicArray& other) {
        if (this != &other) {
            DynamicArray copy(other);
            *this = std::move(copy);
        }
        return *this;
    }

    DynamicArray(DynamicArray&& other) noexcept {
        *this = std::move(other);
    }

    DynamicArray& operator=(DynamicArray&& other) noexcept {
        if (this == &other) return *this;
        clear();
        // Chuyen quyen so huu. Nguon rong va co the dung lai.
        items_ = other.items_;
        size_ = other.size_;
        capacity_ = other.capacity_;
        other.items_ = nullptr;
        other.size_ = 0;
        other.capacity_ = 0;
        return *this;
    }

    std::size_t size() const noexcept { return size_; }
    std::size_t capacity() const noexcept { return capacity_; }
    T* data() noexcept { return items_; }
    const T* data() const noexcept { return items_; }

    T& at(std::size_t i) {
        checkIndex(i);
        return items_[i];
    }

    const T& at(std::size_t i) const {
        checkIndex(i);
        return items_[i];
    }

    void reserve(std::size_t n) {
        if (n <= capacity_) return;
        if (n > std::numeric_limits<std::size_t>::max() / sizeof(T))
            throw std::length_error("array too large");
        std::unique_ptr<T[]> next(new T[n]{});
        for (std::size_t i = 0; i < size_; ++i) next[i] = items_[i];
        delete[] items_;
        items_ = next.release();
        capacity_ = n;
    }

    void pushBack(const T& value) {
        if (size_ == capacity_) {
            // value co the la items_[0]. Giu ban sao truoc khi doi mang.
            T saved{};
            saved = value;
            grow();
            items_[size_] = saved;
        } else {
            items_[size_] = value;
        }
        ++size_;
    }

    // Chen giua O(n). Dung ban tam de tranh dich do dang neu T nem loi.
    void insert(std::size_t index, const T& value) {
        if (index > size_) throw std::out_of_range("insert index");
        if (index == size_) {
            pushBack(value);
            return;
        }
        DynamicArray next(*this);
        next.pushBack(items_[size_ - 1]);
        for (std::size_t i = size_ - 1; i > index; --i)
            next.items_[i] = items_[i - 1];
        next.items_[index] = value;
        *this = std::move(next);
    }

    void erase(std::size_t index) {
        checkIndex(index);
        // Xoa cuoi O(1) cho Stack. Xoa giua O(n), giu suc chua.
        if (index == size_ - 1) {
            const T empty{};
            items_[index] = empty;
            --size_;
            return;
        }
        DynamicArray next;
        next.reserve(capacity_);
        for (std::size_t i = 0; i < size_; ++i)
            if (i != index) next.pushBack(items_[i]);
        *this = std::move(next);
    }

    void clear() noexcept {
        delete[] items_;
        items_ = nullptr;
        size_ = 0;
        capacity_ = 0;
    }
};
} // namespace sr
