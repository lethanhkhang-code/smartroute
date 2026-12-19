#pragma once
#include <vector>
#include "sr/Common.h"

namespace sr {
namespace sorting_detail {

// Range la con tro hoac vector. Hai cach goi dung chung phep truy cap [i].
template<class Range, class T, class Less>
void sortRange(Range& values, std::vector<T>& buffer, std::size_t begin,
               std::size_t end, Less& less) {
    // Divide: doan nua mo [begin, end) co 0 hoac 1 phan tu da co thu tu.
    if (end - begin < 2) return;
    const std::size_t middle = begin + (end - begin) / 2;

    // Conquer: hai nua dung chung bo dem.
    sortRange(values, buffer, begin, middle, less);
    sortRange(values, buffer, middle, end, less);
    if (!less(values[middle], values[middle - 1])) return;

    // Merge: chi can sao luu nua trai. Khi trai con phan tu, out luon < right.
    buffer.clear();
    for (std::size_t i = begin; i < middle; ++i) {
        buffer.push_back(values[i]);
    }
    std::size_t left = 0;
    std::size_t right = middle;
    std::size_t out = begin;
    while (left < buffer.size()) {
        if (right < end && less(values[right], buffer[left])) {
            values[out] = values[right];
            ++right;
        } else {
            // Hoa thi lay trai truoc. Chep ca ban ghi de giu slot goc.
            values[out] = buffer[left];
            ++left;
        }
        ++out;
    }
    // Khi het nua trai, phan con lai ben phai da o dung vi tri.
}

template<class T, class Range, class Less>
void sortAll(Range& values, std::size_t n, Less& less) {
    if (n < 2) return;
    std::vector<T> buffer;
    buffer.reserve(n / 2);
    sortRange(values, buffer, 0, n, less);
}
} // namespace sorting_detail

template<class T, class Less>
void mergeSort(T* a, std::size_t n, Less less) {
    if (n && !a) throw InvalidInput("mergeSort: null buffer");
    sorting_detail::sortAll<T>(a, n, less);
}

template<class T, class Less>
void mergeSort(std::vector<T>& values, Less less) {
    sorting_detail::sortAll<T>(values, values.size(), less);
}
} // namespace sr
