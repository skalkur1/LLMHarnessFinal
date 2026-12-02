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
    void push(T value) {
        data_.push_back(value);
        percolateUp(data_.size() - 1);
    }
    const T& top() const {
        if (data_.empty()) {
            throw std::out_of_range("MinHeap::top on empty heap");
        }
        return data_[0];
    }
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
    void percolateUp(std::size_t nodeIndex) {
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
    void percolateDown(std::size_t nodeIndex) {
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
