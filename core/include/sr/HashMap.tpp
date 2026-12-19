// N2. Mang so huu cac dau chuoi. clear giai phong tung nut bang vong lap.
#pragma once
#include <cmath>
#include <limits>
namespace sr {
template<class K, class V, class H>
HashMap<K,V,H>::HashMap(std::size_t initialBuckets, double maxLoad)
    : count_(initialBuckets), maxLoad_(maxLoad) {
    if (!count_ || !std::isfinite(maxLoad_) || maxLoad_ <= 0)
        throw InvalidInput("HashMap: bad buckets/maxLoad");
    // Kiem tra so byte truoc khi cap phat mang dau chuoi rong.
    count_ = capacityFor(initialBuckets, 0);
    buckets_ = std::make_unique<Node*[]>(count_);
}
template<class K, class V, class H>
HashMap<K,V,H>::~HashMap() { clear(); }

template<class K, class V, class H>
void HashMap<K,V,H>::swapWith(HashMap& other) {
    using std::swap;
    swap(hash_, other.hash_);
    swap(buckets_, other.buckets_);
    swap(count_, other.count_);
    swap(size_, other.size_);
    swap(maxLoad_, other.maxLoad_);
}

template<class K, class V, class H>
HashMap<K,V,H>::HashMap(const HashMap& other)
    : HashMap(other.count_, other.maxLoad_) {
    // Sao chep sau. Constructor uy quyen dam bao huy cac nut da tao neu copy loi.
    hash_ = other.hash_;
    for (std::size_t i = 0; i < count_; ++i) {
        for (const Node* p = other.buckets_[i]; p; p = p->next) {
            buckets_[i] = new Node{p->key, p->value, buckets_[i]};
            ++size_;
        }
    }
}

template<class K, class V, class H>
HashMap<K,V,H>& HashMap<K,V,H>::operator=(const HashMap& other) {
    if (this != &other) {
        HashMap copy(other);
        swapWith(copy);
    }
    return *this;
}

template<class K, class V, class H>
HashMap<K,V,H>::HashMap(HashMap&& other) : HashMap(1, other.maxLoad_) {
    // Nguon nhan lai mot bucket rong de co the dung tiep.
    swapWith(other);
}

template<class K, class V, class H>
HashMap<K,V,H>& HashMap<K,V,H>::operator=(HashMap&& other) {
    if (this != &other) {
        swapWith(other);
        other.clear();
    }
    return *this;
}

template<class K, class V, class H>
typename HashMap<K,V,H>::Node* HashMap<K,V,H>::findNode(const K& key, std::uint64_t hashCode) const noexcept {
    Node* currentNode = buckets_[indexOf(hashCode)];
    while (currentNode) {
        if (currentNode->key == key) return currentNode;
        currentNode = currentNode->next;
    }
    return nullptr;
}

template<class K, class V, class H>
const V* HashMap<K,V,H>::find(const K& key) const noexcept {
    const Node* node = findNode(key, hash_(key));
    if (!node) return nullptr;
    return &node->value;
}

template<class K, class V, class H>
V* HashMap<K,V,H>::find(const K& key) noexcept {
    Node* node = findNode(key, hash_(key));
    if (!node) return nullptr;
    return &node->value;
}

template<class K, class V, class H>
std::size_t HashMap<K,V,H>::capacityFor(std::size_t n, std::size_t elements) const {
    const auto limit = std::numeric_limits<std::size_t>::max() / sizeof(Node*);
    if (!n || n > limit) throw InvalidInput("bucket count");
    while (static_cast<double>(elements) / n > maxLoad_) {
        if (n > limit / 2) throw InvalidInput("capacity");
        n *= 2;
    }
    return n;
}

template<class K, class V, class H>
void HashMap<K,V,H>::rehash(std::size_t n) {
    n = capacityFor(n, size_);
    if (n == count_) return;
    auto newBuckets = std::make_unique<Node*[]>(n);
    // Luu duong di tiep truoc khi noi nut vao dau chuoi moi.
    // Ham bam cua du an la noexcept, khong cap phat lai tung nut.
    for (std::size_t i = 0; i < count_; ++i) {
        Node* currentNode = buckets_[i];
        while (currentNode) {
            Node* nextNode = currentNode->next;
            const std::size_t bucketIndex = hash_(currentNode->key) % n;
            currentNode->next = newBuckets[bucketIndex];
            newBuckets[bucketIndex] = currentNode;
            currentNode = nextNode;
        }
    }
    buckets_.swap(newBuckets);
    count_ = n;
}

template<class K, class V, class H>
bool HashMap<K,V,H>::insert(const K& key, const V& value) {
    const std::uint64_t hashCode = hash_(key);
    if (findNode(key, hashCode)) return false;
    addNode(key, value, hashCode);
    return true;
}

template<class K, class V, class H>
void HashMap<K,V,H>::addNode(const K& key, const V& value, std::uint64_t hashCode) {
    if (size_ == std::numeric_limits<std::size_t>::max())
        throw InvalidInput("HashMap: size overflow");
    const std::size_t capacity = capacityFor(count_, size_ + 1);
    // Nut tam tu huy neu viec tang so bucket that bai.
    std::unique_ptr<Node> node(new Node{key, value, nullptr});
    if (capacity != count_) rehash(capacity);

    // Ma bam giu nguyen nhung so bucket co the da doi sau rehash.
    const std::size_t bucketIndex = indexOf(hashCode);
    node->next = buckets_[bucketIndex];
    buckets_[bucketIndex] = node.release();
    ++size_;
}

template<class K, class V, class H>
void HashMap<K,V,H>::insertOrAssign(const K& key, const V& value) {
    const std::uint64_t hashCode = hash_(key);
    Node* node = findNode(key, hashCode);
    if (node) {
        node->value = value;
    } else {
        addNode(key, value, hashCode);
    }
}

template<class K, class V, class H>
bool HashMap<K,V,H>::erase(const K& key) {
    const std::size_t bucketIndex = indexOf(hash_(key));
    Node* previousNode = nullptr;
    Node* currentNode = buckets_[bucketIndex];
    while (currentNode) {
        if (currentNode->key == key) {
            // Xoa dau thi doi bucket, xoa giua/cuoi thi noi qua nut bi xoa.
            if (previousNode) {
                previousNode->next = currentNode->next;
            } else {
                buckets_[bucketIndex] = currentNode->next;
            }
            delete currentNode;
            --size_;
            return true;
        }
        previousNode = currentNode;
        currentNode = currentNode->next;
    }
    return false;
}

template<class K, class V, class H>
void HashMap<K,V,H>::clear() noexcept {
    if (size_ == 0) return;
    for (std::size_t i = 0; i < count_; ++i) {
        Node*& head = buckets_[i];
        while (head) {
            Node* old = head;
            head = head->next;
            delete old;
        }
    }
    size_ = 0;
}

template<class K, class V, class H>
std::size_t HashMap<K,V,H>::size() const noexcept { return size_; }
template<class K, class V, class H>
std::size_t HashMap<K,V,H>::bucketCount() const noexcept { return count_; }
template<class K, class V, class H>
double HashMap<K,V,H>::loadFactor() const noexcept {
    return static_cast<double>(size_) / count_;
}

template<class K, class V, class H>
std::size_t HashMap<K,V,H>::maxBucketLength() const noexcept {
    std::size_t longest = 0;
    for (std::size_t i = 0; i < count_; ++i) {
        std::size_t length = 0;
        for (const Node* p = buckets_[i]; p; p = p->next) ++length;
        if (length > longest) longest = length;
    }
    return longest;
}
}
