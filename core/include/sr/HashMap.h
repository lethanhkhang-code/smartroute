// SmartRoute V2.5 - HashMap.h
// Owner: N2. Bang bam tu cai, BAM CHUOI RIENG (separate chaining). Khong dung std::unordered_map ben trong.
// Dung cho: Graph (OsmId -> VertexId), PriceCatalog (Place ID -> PriceEntry).
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <memory>
#include "sr/Common.h"

namespace sr {

// Ham bam mac dinh. string: FNV-1a 64 bit. So nguyen: splitmix64.
template <class K> struct DefaultHash;
template <> struct DefaultHash<std::string> {
    std::uint64_t operator()(const std::string& s) const noexcept {
        std::uint64_t h = 14695981039346656037ull;
        // FNV-1a: tron tung byte truoc khi nhan, tran unsigned la co chu y.
        for (unsigned char byte : s) {
            h ^= byte;
            h *= 1099511628211ull;
        }
        return h;
    }
};
template <> struct DefaultHash<std::int64_t> {
    std::uint64_t operator()(std::int64_t k) const noexcept {
        std::uint64_t x = static_cast<std::uint64_t>(k) + 0x9e3779b97f4a7c15ull;
        x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ull;
        x = (x ^ (x >> 27)) * 0x94d049bb133111ebull;
        return x ^ (x >> 31);
    }
};
// Ep moi khoa vao cung mot bucket (T08, T28: thu va cham).
template <class K> struct ConstantHash {
    std::uint64_t operator()(const K&) const noexcept { return 0; }
};

// Bat bien: bucketCount() >= 1; size() / bucketCount() <= maxLoad sau moi insert (rehash x2).
// Do phuc tap: trung binh O(1 + alpha) cho find/insert/erase; xau nhat O(n) (mot bucket).
template <class K, class V, class Hash = DefaultHash<K>>
class HashMap {
public:
    // initialBuckets < 1, maxLoad khong huu han hoac <= 0 -> InvalidInput.
    explicit HashMap(std::size_t initialBuckets = 16, double maxLoad = 0.75);

    ~HashMap();
    HashMap(const HashMap& other);
    HashMap& operator=(const HashMap& other);
    HashMap(HashMap&& other);
    HashMap& operator=(HashMap&& other);

    bool insert(const K& key, const V& value);        // false neu da co (KHONG ghi de)
    void insertOrAssign(const K& key, const V& value);// ghi de neu da co
    V*       find(const K& key) noexcept;              // nullptr neu khong co
    const V* find(const K& key) const noexcept;
    bool contains(const K& key) const noexcept { return find(key) != nullptr; }
    bool erase(const K& key);                          // false neu khong co
    void clear() noexcept;

    std::size_t size() const noexcept;
    std::size_t bucketCount() const noexcept;
    double      loadFactor() const noexcept;           // size / bucketCount
    std::size_t maxBucketLength() const noexcept;      // do dai chuoi dai nhat (de bao cao)
    void        rehash(std::size_t newBucketCount);    // newBucketCount < 1 -> InvalidInput

    // Duyet moi cap (thu tu khong dam bao). f(const K&, const V&).
    template <class F> void forEach(F&& f) const {
        for (std::size_t i = 0; i < count_; ++i) {
            for (const Node* node = buckets_[i]; node; node = node->next) {
                f(node->key, node->value);
            }
        }
    }

private:
    struct Node {
        K key;
        V value;
        Node* next;
    };
    std::unique_ptr<Node*[]> buckets_;
    std::size_t count_ = 0;
    std::size_t size_ = 0;
    double maxLoad_;
    Hash hash_{};

    Node* findNode(const K& key, std::uint64_t hashCode) const noexcept;
    void addNode(const K& key, const V& value, std::uint64_t hashCode);
    std::size_t indexOf(std::uint64_t hashCode) const noexcept { return hashCode % count_; }
    std::size_t capacityFor(std::size_t n, std::size_t elements) const;
    void swapWith(HashMap& other);
};
} // namespace sr
#include "sr/HashMap.tpp"
