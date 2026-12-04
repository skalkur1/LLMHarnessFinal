// include/util/min_heap.h
//
// A binary MIN-heap stored in an array (a std::vector), plus top_k(), which
// uses a size-k min-heap to pick the k largest items in O(n log k).
//
// Rules for this file:
//   * Write sift-up and sift-down yourself.
//   * Do NOT use std::priority_queue, std::make_heap / push_heap / pop_heap /
//     sort_heap, std::sort / stable_sort / partial_sort / nth_element, or
//     std::set / multiset / map / multimap (full list: spec §7.3).
//   * std::vector is fine as the storage array; std::swap, std::reverse and
//     std::pair are fine too.
//
// `Less` is a "less-than" function object, exactly like the one std::sort
// takes: less(a, b) is true when a should come before b. The heap keeps the
// SMALLEST element (by less) at the top.

#pragma once
#include <algorithm>
#include <cstddef>
#include <functional>
#include <stdexcept>
#include <utility>
#include <vector>

template <typename T, typename Less = std::less<T>>
class MinHeap {
public:
    explicit MinHeap(Less less = Less()) : less_(std::move(less)) {}

    // Adds value. O(log n).
    void push(T value) {
        data_.push_back(value);
        percolateUp(data_.size() - 1);
    }

    // The smallest element. Throws std::out_of_range if empty. O(1).
    const T& top() const {
        if (data_.empty()) {
            throw std::out_of_range("MinHeap::top on empty heap");
        }
        return data_[0];
    }

    // Removes and returns the smallest element. Throws std::out_of_range if
    // empty. O(log n).
    T pop() {
        if (data_.empty()) {
            throw std::out_of_range("MinHeap::pop on empty heap");
        }
        T result = data_[0];
        data_[0] = data_[data_.size() - 1];
        data_.pop_back();
        if (!data_.empty()) {
            percolateDown(0);
        }
        return result;
    }

    std::size_t size() const noexcept { return data_.size(); }
    bool        empty() const noexcept { return data_.empty(); }
    void        clear() noexcept { data_.clear(); }

private:
    // Children of index i are 2i+1 and 2i+2; its parent is (i-1)/2.
    void percolateUp(std::size_t nodeIndex) { //same algorithm frm zybooks
        while (nodeIndex > 0) {
            std::size_t parentIndex = (nodeIndex - 1) / 2;
            if (!less_(data_[nodeIndex], data_[parentIndex])) {
                return;
            }
            else {
                std::swap(data_[nodeIndex], data_[parentIndex]);
                nodeIndex = parentIndex;
            }
        }
    }
    void percolateDown(std::size_t nodeIndex) { //same algorithm frm zybooks
        std::size_t childIndex = 2 * nodeIndex + 1;
        while (childIndex < data_.size()) {
            std::size_t minIndex = nodeIndex;
            for (std::size_t i = 0; i < 2 && i + childIndex < data_.size(); i++) {
                if (less_(data_[i + childIndex], data_[minIndex])) {
                    minIndex = i + childIndex;
                }
            }
            if (minIndex == nodeIndex) {
                return;
            }
            else {
                std::swap(data_[nodeIndex], data_[minIndex]);
                nodeIndex = minIndex;
                childIndex = 2 * nodeIndex + 1;
            }
        }
    }
    std::vector<T> data_;
    Less           less_;
};

// Returns the k LARGEST items of `items` (by `less`), largest first.
//   * k == 0 or items empty -> empty result
//   * k >= items.size()     -> every item, largest first
// Must keep a MinHeap of at most k items (the k largest seen so far, with
// the smallest of them on top), so it runs in O(n log k) time and O(k) extra
// space. Items that compare equal may come out in any order.
template <typename T, typename Less = std::less<T>>
std::vector<T> top_k(const std::vector<T>& items, std::size_t k, Less less = Less()) {
    std::vector<T> result;
    if (k == 0) {
        return result;
    }
    MinHeap<T, Less> heap(less);
    for (std::size_t i = 0; i < items.size(); i++) {
        if (heap.size() < k) {
            heap.push(items[i]);
        }
        else if (less(heap.top(), items[i])) {
            heap.pop();
            heap.push(items[i]);
        }
    }
    while (!heap.empty()) {
        result.push_back(heap.pop());
    }
    std::reverse(result.begin(), result.end());
    return result;
}
