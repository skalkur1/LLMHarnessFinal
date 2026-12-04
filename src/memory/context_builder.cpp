// src/memory/context_builder.cpp. Spec §4.4.

#include "memory/context_builder.h"
#include "util/min_heap.h"

#include <utility>
#include <vector>

ContextPlan select_context(const std::vector<ContextItem>& items,
                           std::size_t budget, std::size_t keep_recent) {
    ContextPlan plan;


    std::vector<bool> keep(items.size(), true); // this marks every item as kept to start
    std::vector<bool> isProtected(items.size(), false);
    std::size_t recentStart = 0;
    if (keep_recent < items.size()) { //  avoids the unsigned subtraction wrapping around
        recentStart = items.size() - keep_recent;
    }
    std::size_t total = 0;
    //from spec
    for (std::size_t i = 0; i< items.size(); i++) {
        total = total + items[i].tokens;
        if (items[i].role == Role::System) {
            isProtected[i] = true;
        }
        else if (items[i].pinned) {
            isProtected[i] = true;
        }
        else if (i >= recentStart) {
            isProtected[i] = true;
        }
    }
    if (total > budget) {
        MinHeap<std::pair<int, std::size_t>> heap; // uses zybooks heap, smallest (rank, index) pair stays at the root
        for (std::size_t i = 0; i < items.size(); i++) {
            if (!isProtected[i]) {
                std::pair<int, std::size_t> entry(drop_rank(items[i].role),i);
                heap.push(entry); // uses zybooks heap insert with percolate up
            }
        }

        while (total > budget &&  !heap.empty()) {
            std::pair<int, std::size_t> next = heap.pop(); // uses zybooks heap remove with percolate down
            std::size_t index = next.second;
            keep[index] = false; // this wil drop the lowest rank, oldest item
            total = total - items[index].tokens;
        }

    }
    //keep is a vector of bools? indices of the kept items
    for (std::size_t i = 0; i <items.size(); i++) {
        if (keep[i]) {
            plan.keep.push_back(i);
        }
    }


    plan.total_tokens = total;
    if (total>budget) { // this allows the protected items to stay even if they are too big
        plan.over_budget = true;
    }
    else {

        plan.over_budget = false;
    }
    return plan;
}
