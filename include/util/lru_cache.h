#pragma once
#include <cstddef>
#include <functional>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename Key, typename Value, typename Hash = std::hash<Key>>
class LruCache {
public:
    struct Stats {
        std::size_t hits = 0;
        std::size_t misses = 0;
        std::size_t evictions = 0;
    };
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {}
    ~LruCache() { clear(); }
    LruCache(const LruCache&) = delete;
    LruCache& operator=(const LruCache&) = delete;
    const Value* get(const Key& key) {
        if (map_.count(key) == 0) {
            stats_.misses++;
            return nullptr;
        }
        Node* curNode = map_.at(key);
        removeNode(curNode);
        prependNode(curNode);
        stats_.hits++;
        return &curNode->value;
    }
    void put(const Key& key, Value value) {
        if (capacity_ == 0) {
            return;
        }
        if (map_.count(key) > 0) {
            Node* curNode = map_.at(key);
            curNode->value = value;
            removeNode(curNode);
            prependNode(curNode);
            return;
        }
        if (map_.size() >= capacity_) {
            Node* victim = tail_;
            removeNode(victim);
            map_.erase(victim->key);
            delete victim;
            stats_.evictions++;
        }
        Node* newNode = new Node{key, value, nullptr, nullptr};
        prependNode(newNode);
        map_[key] = newNode;
    }
    bool contains(const Key& key) const {
        if (map_.count(key) > 0) {
            return true;
        }
        else {
            return false;
        }
    }
    bool erase(const Key& key) {
        if (map_.count(key) == 0) {
            return false;
        }
        Node* curNode = map_.at(key);
        removeNode(curNode);
        map_.erase(key);
        delete curNode;
        return true;
    }
    void clear() {
        Node* curNode = head_;
        while (curNode != nullptr) {
            Node* nextNode = curNode->next;
            delete curNode;
            curNode = nextNode;
        }
        map_.clear();
        head_ = nullptr;
        tail_ = nullptr;
    }
    std::size_t size() const noexcept { return map_.size(); }
    std::size_t capacity() const noexcept { return capacity_; }
    Stats       stats() const noexcept { return stats_; }
    std::vector<Key> keys_mru_to_lru() const {
        std::vector<Key> out;
        for (Node* n = head_; n != nullptr; n = n->next) out.push_back(n->key);
        return out;
    }

private:
    struct Node {
        Key   key;
        Value value;
        Node* prev;
        Node* next;
    };
    void prependNode(Node* newNode) {
        if (head_ == nullptr) {
            head_ = newNode;
            tail_ = newNode;
        }
        else {
            newNode->next = head_;
            head_->prev = newNode;
            head_ = newNode;
        }
    }
    void removeNode(Node* curNode) {
        Node* sucNode = curNode->next;
        Node* predNode = curNode->prev;
        if (sucNode != nullptr) {
            sucNode->prev = predNode;
        }
        if (predNode != nullptr) {
            predNode->next = sucNode;
        }
        if (curNode == head_) {
            head_ = sucNode;
        }
        if (curNode == tail_) {
            tail_ = predNode;
        }
        curNode->next = nullptr;
        curNode->prev = nullptr;
    }
    std::unordered_map<Key, Node*, Hash> map_;
    Node*       head_ = nullptr;
    Node*       tail_ = nullptr;
    std::size_t capacity_;
    Stats       stats_;
};
