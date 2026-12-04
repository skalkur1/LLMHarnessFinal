// tests/final/test_final.cpp — YOUR TEST SUITE (spec §8).
//
// You need at least 20 tests. The 8 examples below are given and count:
//   Memory  (4): heap, lru, bst, ctx
//   Policy  (2): pol x2
//   Skills  (2): graph, index
// Write at least 12 more of your own, covering the list in spec §8.
// Name tests <area>_<what> with the areas heap, lru, bst, ctx, pol, graph,
// index, so the summary groups them.
//
//   ./build/test_final              run everything
//   ./build/test_final lru_         only tests whose names start with lru_
//   ./build/test_final =lru_evicts_least_recently_used    one test, exactly
//   ./build/test_final --list       list test names
//
// If a sanitizer error (ASan/UBSan) aborts the run, the tests after it do
// not run: rerun the failing test alone with =its_name and read the FIRST
// stack frame that is in your own file.
//
// CHECK_EQ(a, b) prints both values when it fails (vectors too), so prefer
// it over CHECK(a == b).
//
// Helpers you can use (tests/test_helpers.h): TempDir, write_text,
// write_skill, FixedPolicy, ScriptedConfirmer, LinesInput, StringOutput,
// parse_ok, args1. ManualClock is in policy/policy.h.

#include "../mini_test.h"
#include "../test_helpers.h"

#include "memory/context_builder.h"
#include "memory/memory_index.h"
#include "memory/memory_store.h"
#include "policy/policies.h"
#include "policy/policy_chain.h"
#include "skills/dep_graph.h"
#include "skills/skill_catalog.h"
#include "skills/skill_index.h"
#include "util/lru_cache.h"
#include "util/min_heap.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

// =========================================================================
// Memory — 4 examples
// =========================================================================

// Example 1 (heap): items come back smallest first, duplicates included.
TEST(heap_pops_in_order) {
    MinHeap<int> h;
    for (int x : {5, 1, 4, 1, 3}) h.push(x);
    CHECK_EQ(h.size(), std::size_t{5});
    CHECK_EQ(h.top(), 1);
    std::vector<int> got;
    while (!h.empty()) got.push_back(h.pop());
    CHECK_EQ(got, (std::vector<int>{1, 1, 3, 4, 5}));
}

// Example 2 (lru): the least recently USED entry is evicted, and get()
// counts as a use.
TEST(lru_evicts_least_recently_used) {
    LruCache<std::string, int> c(2);
    c.put("a", 1);
    c.put("b", 2);
    REQUIRE(c.get("a") != nullptr);   // "a" is now the most recent
    c.put("c", 3);                    // full: "b" must go
    CHECK(c.contains("a"));
    CHECK(!c.contains("b"));
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<std::string>{"c", "a"}));
    CHECK_EQ(c.stats().evictions, std::size_t{1});
}

// Example 3 (bst): removing a node with two children keeps the tree sorted,
// keeps every other record, and lowers size() by exactly one.
TEST(bst_remove_two_children) {
    MemoryIndex t;
    for (std::uint64_t id : {50, 30, 70, 60, 80}) REQUIRE(t.insert(MemoryRecord{id, "m" + std::to_string(id)}));
    REQUIRE(t.remove(70));
    std::vector<std::uint64_t> ids;
    t.for_each_in_order([&](const MemoryRecord& r) { ids.push_back(r.id); });
    CHECK_EQ(ids, (std::vector<std::uint64_t>{30, 50, 60, 80}));
    CHECK(t.find(70) == nullptr);
    REQUIRE(t.find(80) != nullptr);
    CHECK_EQ(t.find(80)->text, std::string("m80"));
    CHECK_EQ(t.size(), std::size_t{4});
}

// Example 4 (ctx): the worked example in spec §4.4.
TEST(ctx_spec_example) {
    std::vector<ContextItem> items{
        {Role::System, 10, false},     // 0  protected
        {Role::User, 10, false},       // 1
        {Role::Assistant, 10, false},  // 2  dropped 3rd (oldest assistant)
        {Role::Tool, 10, false},       // 3  dropped 1st
        {Role::Assistant, 10, false},  // 4
        {Role::Tool, 10, false},       // 5  dropped 2nd
        {Role::User, 10, false},       // 6  recent: protected
        {Role::Assistant, 10, false}}; // 7  recent: protected
    ContextPlan p = select_context(items, 50, 2);
    CHECK_EQ(p.keep, (std::vector<std::size_t>{0, 1, 4, 6, 7}));
    CHECK_EQ(p.total_tokens, std::size_t{50});
    CHECK(!p.over_budget);
}

// =========================================================================
// Policy — 2 examples
// =========================================================================

// Example 5 (pol): the sliding window. A request exactly `window` seconds
// after an allowed one no longer counts it.
TEST(pol_rate_limit_window_boundary) {
    ManualClock clock(100);
    RateLimitPolicy p(2, 10.0, clock);   // at most 2 per 10 s
    CommandRequest req;
    req.program = "ls";
    CHECK(p.evaluate(req).kind == Decision::Kind::Allow);   // t = 100
    clock.advance(1);
    CHECK(p.evaluate(req).kind == Decision::Kind::Allow);   // t = 101
    clock.advance(1);
    CHECK(p.evaluate(req).kind == Decision::Kind::Deny);    // t = 102: two in the window
    clock.advance(8);
    CHECK(p.evaluate(req).kind == Decision::Kind::Allow);   // t = 110: 100 has left (110 - 100 = 10)
    CHECK(p.tracked() <= 2u);
}

// Example 6 (pol): first Deny wins and later policies are not asked; with no
// Deny, the FIRST Ask is returned unchanged.
TEST(pol_chain_first_deny_stops_first_ask_wins) {
    auto ask1 = std::make_unique<FixedPolicy>(Decision::Kind::Ask, "ask1");
    auto ask2 = std::make_unique<FixedPolicy>(Decision::Kind::Ask, "ask2");
    PolicyChain chain;
    REQUIRE(chain.add(std::make_unique<FixedPolicy>(Decision::Kind::Allow, "ok")));
    REQUIRE(chain.add(std::move(ask1)));
    REQUIRE(chain.add(std::move(ask2)));
    CommandRequest req;
    req.program = "git";
    Decision d = chain.evaluate(req);
    CHECK(d.kind == Decision::Kind::Ask);
    CHECK_EQ(d.policy, std::string("ask1"));

    auto deny = std::make_unique<FixedPolicy>(Decision::Kind::Deny, "no");
    auto after = std::make_unique<FixedPolicy>(Decision::Kind::Allow, "after");
    FixedPolicy* after_ptr = after.get();   // still valid: the chain owns it now
    REQUIRE(chain.add(std::move(deny)));
    REQUIRE(chain.add(std::move(after)));
    d = chain.evaluate(req);
    CHECK(d.kind == Decision::Kind::Deny);
    CHECK_EQ(d.policy, std::string("no"));
    CHECK_EQ(after_ptr->calls, 0);     // never evaluated: the chain stopped at the Deny
}

// =========================================================================
// Skills — 2 examples
// =========================================================================

// Example 7 (graph): post-order load order, and a cycle message that lists
// only the nodes still on the DFS path (b is already finished).
TEST(graph_order_and_cycle_message) {
    DepGraph g;
    for (const char* n : {"a", "b", "c", "d"}) g.add_node(n);
    g.add_edge("a", "b");   // a requires b
    g.add_edge("a", "c");
    g.add_edge("b", "d");
    g.add_edge("c", "d");   // diamond: d is reached twice, but it is not a cycle
    std::vector<std::string> order;
    std::string error;
    REQUIRE(g.order_from("a", &order, &error));
    CHECK_EQ(order, (std::vector<std::string>{"d", "b", "c", "a"}));

    g.add_edge("c", "a");   // now a -> c -> a is a cycle
    CHECK(!g.order_from("a", &order, &error));
    CHECK_EQ(error, std::string("cycle: a -> c -> a"));
}

// Example 8 (index): rank by number of distinct query words; ties go to the
// smaller doc id.
TEST(index_ranking_and_ties) {
    SkillIndex ix;
    ix.add(0, "format numbers");
    ix.add(1, "csv report with table and numbers");
    ix.add(2, "table format");
    ix.add(3, "unrelated");
    CHECK_EQ(ix.search("csv table numbers", 10), (std::vector<std::size_t>{1, 0, 2}));
    CHECK_EQ(ix.search("format table", 1), (std::vector<std::size_t>{2}));
    REQUIRE(ix.postings("numbers") != nullptr);
    CHECK_EQ(*ix.postings("numbers"), (std::vector<std::size_t>{0, 1}));
}

// =========================================================================
// Your tests (at least 12 more). Spec §8 lists what they must cover.
// =========================================================================

// Test 9 (heap): if the heap is empty, top() and pop() should throw. We also
// check this again after putting one item in and taking it back out.
TEST(heap_empty_throws) {
    MinHeap<int> heap;
    CHECK_THROWS(heap.top(), std::out_of_range);
    CHECK_THROWS(heap.pop(), std::out_of_range);
    heap.push(7);
    CHECK_EQ(heap.pop(), 7);
    CHECK(heap.empty()); // this checks the heap is empty again after one push and one pop
    CHECK_THROWS(heap.top(), std::out_of_range);
    CHECK_THROWS(heap.pop(), std::out_of_range);
}

// Test 10 (heap): try top_k with k = 0 and with k bigger than the list, then
// make sure it picks the same 10 numbers a full sort would. It also prints
// how long top_k and std::sort take on 100,000 numbers.
TEST(heap_topk_edges_and_timing) {
    std::vector<int> small;
    small.push_back(4);
    small.push_back(9);
    small.push_back(1);
    CHECK_EQ(top_k(small, 0).size(), std::size_t{0}); // k = 0 gives nothing back
    CHECK_EQ(top_k(small, 10), (std::vector<int>{9, 4, 1})); // k > n gives every item, largest first

    std::srand(309);
    std::vector<int> numbers;
    for (int i = 0; i < 100000; i++) {
        numbers.push_back(std::rand() % 50000); // small range so there are duplicates too
    }

    std::chrono::steady_clock::time_point startTopK = std::chrono::steady_clock::now();
    std::vector<int> best = top_k(numbers, 10); // uses zybooks min heap, keeps only 10 items in the heap
    std::chrono::steady_clock::time_point endTopK = std::chrono::steady_clock::now();

    std::vector<int> sorted = numbers;
    std::chrono::steady_clock::time_point startSort = std::chrono::steady_clock::now();
    std::sort(sorted.begin(), sorted.end());
    std::chrono::steady_clock::time_point endSort = std::chrono::steady_clock::now();

    std::vector<int> expected;
    for (int i = 0; i < 10; i++) {
        expected.push_back(sorted[sorted.size() - 1 - i]); // this takes the 10 largest from the back of the sorted copy
    }
    CHECK_EQ(best, expected);

    double topKMicros = std::chrono::duration<double, std::micro>(endTopK - startTopK).count();
    double sortMicros = std::chrono::duration<double, std::micro>(endSort - startSort).count();
    std::cout << "    [timing] top_k (k=10) on 100000 numbers: " << topKMicros << " us\n";
    std::cout << "    [timing] std::sort on 100000 numbers:    " << sortMicros << " us\n";
}

// Test 11 (lru): putting a key that is already there just changes its value
// (nothing gets kicked out), get() moves a key to the front, and the hit,
// miss and eviction counts come out right.
TEST(lru_update_refresh_and_stats) {
    LruCache<std::string, int> cache(3);
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("c", 3);
    cache.put("a", 10); // existing key: new value and moved to the front, nothing evicted
    CHECK_EQ(cache.size(), std::size_t{3});
    CHECK_EQ(cache.stats().evictions, std::size_t{0});
    CHECK_EQ(cache.keys_mru_to_lru(), (std::vector<std::string>{"a", "c", "b"}));

    const int* value = cache.get("a");
    REQUIRE(value != nullptr);
    CHECK_EQ(*value, 10);

    REQUIRE(cache.get("b") != nullptr); // b was the oldest, get moves it to the front
    CHECK_EQ(cache.keys_mru_to_lru(), (std::vector<std::string>{"b", "a", "c"}));

    cache.put("d", 4); // full, so c (now the oldest) is evicted
    CHECK(!cache.contains("c"));
    CHECK(cache.get("c") == nullptr);
    CHECK_EQ(cache.keys_mru_to_lru(), (std::vector<std::string>{"d", "b", "a"}));

    CHECK_EQ(cache.stats().hits, std::size_t{2});
    CHECK_EQ(cache.stats().misses, std::size_t{1});
    CHECK_EQ(cache.stats().evictions, std::size_t{1});
}

// Test 12 (lru): a cache with room for 0 never keeps anything, a cache with
// room for 1 kicks out the old key every time, and erase works whether the
// key is at the front, the middle or the back of the list.
TEST(lru_capacity_zero_one_and_erase) {
    LruCache<std::string, int> zeroCache(0);
    zeroCache.put("x", 1);
    CHECK_EQ(zeroCache.size(), std::size_t{0});
    CHECK(!zeroCache.contains("x"));
    CHECK(zeroCache.get("x") == nullptr);
    CHECK_EQ(zeroCache.stats().evictions, std::size_t{0}); // nothing was stored, so nothing was evicted

    LruCache<std::string, int> oneCache(1);
    oneCache.put("a", 1);
    oneCache.put("b", 2);
    CHECK(!oneCache.contains("a"));
    CHECK_EQ(oneCache.keys_mru_to_lru(), (std::vector<std::string>{"b"}));
    CHECK_EQ(oneCache.stats().evictions, std::size_t{1});

    LruCache<std::string, int> cache(5);
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("c", 3);
    cache.put("d", 4);
    cache.put("e", 5);
    CHECK_EQ(cache.keys_mru_to_lru(), (std::vector<std::string>{"e", "d", "c", "b", "a"}));

    CHECK(cache.erase("e")); // uses zybooks remove on the head node
    CHECK_EQ(cache.keys_mru_to_lru(), (std::vector<std::string>{"d", "c", "b", "a"}));
    CHECK(cache.erase("c")); // middle node
    CHECK_EQ(cache.keys_mru_to_lru(), (std::vector<std::string>{"d", "b", "a"}));
    CHECK(cache.erase("a")); // tail node
    CHECK_EQ(cache.keys_mru_to_lru(), (std::vector<std::string>{"d", "b"}));
    CHECK(!cache.erase("zzz"));

    cache.put("f", 6); // this makes sure head and tail are still linked right after the erases
    CHECK_EQ(cache.keys_mru_to_lru(), (std::vector<std::string>{"f", "d", "b"}));
    CHECK_EQ(cache.size(), std::size_t{3});
    CHECK_EQ(cache.stats().evictions, std::size_t{0}); // erase is not an eviction
}

// Test 13 (bst): builds a small tree drawn below and removes a leaf, a node
// with one child, and the root. Also checks that duplicates are rejected and
// the in-order walk stays sorted. Then it prints the tree height for ids
// 1..1000 added in order vs. shuffled, to show how lopsided the first one gets.
TEST(bst_remove_cases_and_height) {
    //            50
    //          /    \    (drawn by hand)
    //        30      70
    //       /  \    /  \   (left and right children)
    //     20   40  60   80
    //    /
    //  10
    MemoryIndex tree;
    std::vector<std::uint64_t> startIds{50, 30, 70, 20, 40, 60, 80, 10};
    for (std::size_t i = 0; i < startIds.size(); i++) {
        REQUIRE(tree.insert(MemoryRecord{startIds[i], "m" + std::to_string(startIds[i])}));
    }
    CHECK_EQ(tree.height(), std::size_t{4}); // 50 -> 30 -> 20 -> 10
    CHECK(!tree.insert(MemoryRecord{30, "copy"})); // uses zybooks bstinsertkey, duplicates are rejected
    CHECK_EQ(tree.size(), std::size_t{8});
    CHECK_EQ(tree.find(30)->text, std::string("m30")); // the duplicate did not overwrite the record

    CHECK(tree.remove(10)); // case 1: leaf
    CHECK_EQ(tree.height(), std::size_t{3});

    REQUIRE(tree.insert(MemoryRecord{65, "m65"})); // gives 60 a single right child
    CHECK(tree.remove(60)); // case 2: one child, 65 takes its place under 70
    CHECK(tree.find(65) != nullptr);

    CHECK(tree.remove(50)); // case 3: root with two children, successor is 65
    CHECK(tree.find(50) == nullptr);
    CHECK(!tree.remove(50));

    std::vector<std::uint64_t> ids;
    tree.for_each_in_order([&](const MemoryRecord& r) { ids.push_back(r.id); });
    CHECK_EQ(ids, (std::vector<std::uint64_t>{20, 30, 40, 65, 70, 80})); // in order is still sorted
    CHECK_EQ(tree.size(), std::size_t{6});

    MemoryIndex smallTree;
    smallTree.insert(MemoryRecord{5, "five"});
    smallTree.insert(MemoryRecord{3, "three"});
    CHECK(smallTree.remove(5)); // root with only a left child
    REQUIRE(smallTree.find(3) != nullptr);
    CHECK(smallTree.remove(3)); // root that is also a leaf
    CHECK_EQ(smallTree.size(), std::size_t{0});
    CHECK_EQ(smallTree.height(), std::size_t{0});

    MemoryIndex sequentialTree;
    for (std::uint64_t id = 1; id <= 1000; id++) {
        sequentialTree.insert(MemoryRecord{id, "x"});
    }

    std::vector<std::uint64_t> shuffledIds;
    for (std::uint64_t id = 1; id <= 1000; id++) {
        shuffledIds.push_back(id);
    }
    std::srand(309);
    for (std::size_t i = shuffledIds.size() - 1; i > 0; i--) {
        std::size_t j = std::rand() % (i + 1); // this swaps each spot with a random earlier spot to shuffle
        std::swap(shuffledIds[i], shuffledIds[j]);
    }
    MemoryIndex shuffledTree;
    for (std::size_t i = 0; i < shuffledIds.size(); i++) {
        shuffledTree.insert(MemoryRecord{shuffledIds[i], "x"});
    }

    CHECK_EQ(sequentialTree.height(), std::size_t{1000}); // every node only has a right child, like a linked list
    CHECK(shuffledTree.height() < 100);
    std::cout << "    [height] ids 1..1000 in order: " << sequentialTree.height() << "\n";
    std::cout << "    [height] ids 1..1000 shuffled: " << shuffledTree.height() << "\n";
}

// Test 14 (ctx): if everything fits, nothing gets dropped. If not, tool
// results go first and then the oldest messages. System, pinned and recent
// messages always stay, even if that means going over the budget.
TEST(ctx_over_budget_and_protected) {
    std::vector<ContextItem> fits{
        {Role::User, 10, false},
        {Role::Assistant, 10, false},
        {Role::Tool, 10, false}};
    ContextPlan fitsPlan = select_context(fits, 100, 1);
    CHECK_EQ(fitsPlan.keep, (std::vector<std::size_t>{0, 1, 2}));
    CHECK_EQ(fitsPlan.total_tokens, std::size_t{30});
    CHECK(!fitsPlan.over_budget);

    std::vector<ContextItem> order{
        {Role::User, 10, false},       // 0  user: survives even though it is the oldest
        {Role::Assistant, 10, false},  // 1  dropped 2nd (oldest assistant)
        {Role::Tool, 10, false},       // 2  dropped 1st (tool is cheapest)
        {Role::Assistant, 10, false},  // 3
        {Role::User, 10, false}};      // 4  recent: protected
    ContextPlan orderPlan = select_context(order, 30, 1);
    CHECK_EQ(orderPlan.keep, (std::vector<std::size_t>{0, 3, 4}));
    CHECK_EQ(orderPlan.total_tokens, std::size_t{30});
    CHECK(!orderPlan.over_budget); // exactly equal to the budget still fits

    std::vector<ContextItem> tooBig{
        {Role::System, 30, false},     // 0  system: protected
        {Role::User, 10, true},        // 1  pinned: protected
        {Role::Tool, 10, false},       // 2  dropped
        {Role::User, 10, false},       // 3  dropped
        {Role::Assistant, 10, false}}; // 4  recent: protected
    ContextPlan bigPlan = select_context(tooBig, 20, 1);
    CHECK_EQ(bigPlan.keep, (std::vector<std::size_t>{0, 1, 4}));
    CHECK_EQ(bigPlan.total_tokens, std::size_t{50});
    CHECK(bigPlan.over_budget); // this checks the flag is set when only protected items are left and they still do not fit
}


// Test 15 (pol): the allowlist only lets in programs that match a name on the
// list exactly, so "LS" or "gitx" get denied.
TEST(pol_allowlist_cases) {
    AllowlistPolicy policy(std::vector<std::string>{"ls", "git"});
    CommandRequest req;
    req.program = "ls";
    Decision d = policy.evaluate(req);
    CHECK(d.kind == Decision::Kind::Allow);
    CHECK_EQ(d.policy, std::string("allowlist"));
    CHECK(!d.reason.empty());

    req.program = "rm";
    d = policy.evaluate(req);
    CHECK(d.kind == Decision::Kind::Deny);
    CHECK_EQ(d.policy, std::string("allowlist"));
    CHECK(!d.reason.empty());

    req.program = "LS"; // different case is not an exact match
    CHECK(policy.evaluate(req).kind == Decision::Kind::Deny);
    req.program = "gitx"; // a longer name is not an exact match either
    CHECK(policy.evaluate(req).kind == Decision::Kind::Deny);

    
}


// Test 16 (pol): a command gets denied if a bad pattern like ";" or "rm -rf"
// shows up anywhere in it. An empty pattern should not block everything.
TEST(pol_argument_pattern_cases) {
    ArgumentPatternPolicy policy(std::vector<std::string>{";", "rm -rf", ""});
    CommandRequest req;
    req.program = "rm";
    req.args = std::vector<std::string>{"-rf", "/"}; // command line is "rm -rf /"
    Decision d = policy.evaluate(req);
    CHECK(d.kind == Decision::Kind::Deny);
    CHECK_EQ(d.policy, std::string("patterns"));

    req.program = "ls";
    req.args = std::vector<std::string>{"a;b"};
    CHECK(policy.evaluate(req).kind == Decision::Kind::Deny);

    req.program = "ls";
    req.args = std::vector<std::string>{"-la"};
    d = policy.evaluate(req);
    CHECK(d.kind == Decision::Kind::Allow); // the empty pattern must not match everything
    CHECK(!d.reason.empty());
}

// Test 17 (pol): the confirm policy asks the user first for programs on its
// list (git, python3) and just allows anything else.
TEST(pol_confirm_cases) {
    ConfirmPolicy policy(std::vector<std::string>{"git", "python3"});
    CommandRequest req;

    req.program = "git";
    Decision d = policy.evaluate(req);
    CHECK(d.kind == Decision::Kind::Ask);
    CHECK_EQ(d.policy, std::string("confirm"));
    CHECK(!d.reason.empty());

    req.program = "python3";
    CHECK(policy.evaluate(req).kind == Decision::Kind::Ask);

   
    req.program = "ls";
    d = policy.evaluate(req);
    CHECK(d.kind == Decision::Kind::Allow);
    CHECK(!d.reason.empty());
}

// Test 18 (pol): an empty chain says no, and a chain where everyone allows
// says yes. Then we put a chain inside another chain: once the inner one hits
// a Deny, nothing after it should run, in either chain.
TEST(pol_nested_chain_short_circuit) {
    CommandRequest req;
    req.program = "ls";


    PolicyChain emptyChain;
    Decision d = emptyChain.evaluate(req);
    CHECK(d.kind == Decision::Kind::Deny);
    CHECK_EQ(d.policy, std::string("chain"));
    CHECK(!emptyChain.add(nullptr));
    CHECK_EQ(emptyChain.size(), std::size_t{0});

    PolicyChain allowChain;
    allowChain.add(std::make_unique<FixedPolicy>(Decision::Kind::Allow, "ok1"));
    allowChain.add(std::make_unique<FixedPolicy>(Decision::Kind::Allow, "ok2"));
    d = allowChain.evaluate(req);
    CHECK(d.kind == Decision::Kind::Allow);
    CHECK_EQ(d.policy, std::string("chain"));
    CHECK(!d.reason.empty());

    std::unique_ptr<FixedPolicy> innerAfter = std::make_unique<FixedPolicy>(Decision::Kind::Allow, "innerafter");
    std::unique_ptr<FixedPolicy> outerAfter = std::make_unique<FixedPolicy>(Decision::Kind::Allow, "outerafter");
    FixedPolicy* innerAfterPtr = innerAfter.get(); // this keeps a pointer so the call count can be read later
    FixedPolicy* outerAfterPtr = outerAfter.get();

    std::unique_ptr<PolicyChain> inner = std::make_unique<PolicyChain>();
    inner->add(std::make_unique<FixedPolicy>(Decision::Kind::Allow, "innerok"));
    inner->add(std::make_unique<FixedPolicy>(Decision::Kind::Deny, "innerno"));
    inner->add(std::move(innerAfter));

    PolicyChain outer;
    
    outer.add(std::make_unique<FixedPolicy>(Decision::Kind::Ask, "outerask"));
    outer.add(std::move(inner)); // a chain is a policy too, so it can be a child
    outer.add(std::move(outerAfter));

    CHECK_EQ(outer.size(), std::size_t{3});

    d = outer.evaluate(req);

    CHECK(d.kind == Decision::Kind::Deny); // deny beats the earlier ask
    CHECK_EQ(d.policy, std::string("innerno"));
    CHECK_EQ(innerAfterPtr->calls, 0);
    CHECK_EQ(outerAfterPtr->calls, 0);
}

// Test 19 (graph): a skill that requires itself is a cycle, asking for a skill
// that doesn't exist gives "unknown", and requiring a skill that isn't there
// gives "missing". Each error message has to match exactly

TEST(graph_self_loop_and_missing) {
    DepGraph g;
    CHECK(g.add_node("a"));
    CHECK(!g.add_node("a")); // already a node
    CHECK(g.add_edge("a", "a"));
    CHECK(!g.add_edge("a", "a")); // same edge twice
    CHECK(!g.add_edge("nope", "a")); // from is not a node
    CHECK_EQ(g.node_count(), std::size_t{1});

    std::vector<std::string> order;
    std::string error;
    CHECK(!g.order_from("a", &order, &error));
    CHECK_EQ(error, std::string("cycle: a -> a"));

    CHECK(!g.order_from("zzz", &order, &error));
    CHECK_EQ(error, std::string("unknown: zzz"));

    DepGraph g2;
    g2.add_node("x");
    g2.add_node("y");
    CHECK(g2.add_edge("x", "y"));
    CHECK(g2.add_edge("y", "ghost")); // allowed here, reported later by order_from
    CHECK(!g2.has_node("ghost"));
    CHECK(!g2.order_from("x", &order, &error));
    CHECK_EQ(error, std::string("missing: ghost (required by y)"));
    CHECK_EQ(g2.requirements("y"), (std::vector<std::string>{"ghost"}));
    CHECK(g2.requirements("nobody").empty());
}

// Test 20 (graph): a simple a -> b -> c -> d chain loads in reverse, a loop of
// three skills gives the right cycle message and dependents() lists the
// closest skills first, and alphabetically only when their the same distance away.
TEST(graph_chain_cycle_and_dependents) {
    DepGraph chain;
    chain.add_node("a");
    chain.add_node("b");
    chain.add_node("c");
    chain.add_node("d");
    chain.add_edge("a", "b");
    chain.add_edge("b", "c");
    chain.add_edge("c", "d");
    std::vector<std::string> order;
    std::string error;
    REQUIRE(chain.order_from("a", &order, &error));
    CHECK_EQ(order, (std::vector<std::string>{"d", "c", "b", "a"})); // uses zybooks recursivedfs, post order puts a last
    REQUIRE(chain.order_from("c", &order, &error));
    CHECK_EQ(order, (std::vector<std::string>{"d", "c"}));

    DepGraph cycle;
    cycle.add_node("x");
    cycle.add_node("y");
    cycle.add_node("z");
    cycle.add_edge("x", "y");
    cycle.add_edge("y", "z");
    cycle.add_edge("z", "x");
    CHECK(!cycle.order_from("x", &order, &error));
    CHECK_EQ(error, std::string("cycle: x -> y -> z -> x"));
    CHECK_EQ(cycle.dependents("x"), (std::vector<std::string>{"z", "y"})); // x itself is never in its own list

    //   zeta -> base, beta -> base, alpha -> zeta, omega -> alpha
    DepGraph g;
    g.add_node("base");
    g.add_node("zeta");
    g.add_node("beta");
    g.add_node("alpha");
    g.add_node("omega");
    g.add_edge("zeta", "base");
    g.add_edge("beta", "base");
    g.add_edge("alpha", "zeta");
    g.add_edge("omega", "alpha");
    CHECK_EQ(g.dependents("base"), (std::vector<std::string>{"beta", "zeta", "alpha", "omega"})); // uses zybooks graphbfs, nearest first then alphabetical
    CHECK(g.dependents("omega").empty());
    CHECK(g.dependents("unknown").empty());

    g.add_edge("beta", "ghost"); // ghost is not a node but it still has a dependent
    CHECK_EQ(g.dependents("ghost"), (std::vector<std::string>{"beta"}));
}

// Test 21 (index): a word that shows up several times in one document is only
// listed once for it, and empty searches return nothing. Then it times our
// search against linear_search on 100, 1,000 and 5,000 made-up documents.
TEST(index_postings_once_and_timing) {
    SkillIndex ix;
    ix.add(0, "csv csv CSV report");
    ix.add(1, "csv data");
    REQUIRE(ix.postings("csv") != nullptr);
    CHECK_EQ(*ix.postings("csv"), (std::vector<std::size_t>{0, 1})); // doc 0 is listed once even with csv three times
    CHECK(ix.postings("missing") == nullptr);
    CHECK_EQ(ix.word_count(), std::size_t{3}); // csv, report, data
    CHECK_EQ(ix.search("csv csv", 10), (std::vector<std::size_t>{0, 1})); // a repeated query word counts once, so it is a tie
    CHECK(ix.search("csv", 0).empty());
    CHECK(ix.search("", 10).empty());
    CHECK(ix.search("nothing here", 10).empty());

    std::vector<std::string> wordList{"read", "write", "csv", "json", "table", "chart", "file", "parse",
                                      "number", "format", "report", "data", "graph", "skill", "load", "save",
                                      "sort", "find", "list", "text", "plot", "sum", "merge", "split"};
    std::vector<std::string> queries{"csv report", "json parse file", "chart plot data", "merge split text",
                                     "find sort list", "save load skill", "number format sum", "graph table"};
    std::vector<std::size_t> docCounts{100, 1000, 5000};
    int repeats = 50;

    std::srand(309);
    for (std::size_t c = 0; c < docCounts.size(); c++) {
        SkillIndex index;
        std::vector<std::string> docs;
        for (std::size_t d = 0; d < docCounts[c]; d++) {
            std::string text = "";
            for (int w = 0; w < 6; w++) {
                text = text + wordList[std::rand() % wordList.size()] + " "; // this builds a random 6 word document
            }
            docs.push_back(text);
            index.add(d, text);
        }

        for (std::size_t q = 0; q < queries.size(); q++) {
            CHECK_EQ(index.search(queries[q], 5), linear_search(docs, queries[q], 5)); // both must give the same answer
        }

        std::chrono::steady_clock::time_point startIndex = std::chrono::steady_clock::now();
        for (int r = 0; r<repeats; r++) {
            for (std::size_t q = 0; q < queries.size(); q++) {
                index.search(queries[q], 5);
            }
        }
        std::chrono::steady_clock::time_point endIndex = std::chrono::steady_clock::now();

        std::chrono::steady_clock::time_point startLinear = std::chrono::steady_clock::now();
        for (int r = 0; r<repeats; r++) {
            for (std::size_t q = 0; q < queries.size(); q++) {
                linear_search(docs, queries[q], 5);
            }
        }
        std::chrono::steady_clock::time_point endLinear = std::chrono::steady_clock::now();

        double totalQueries = repeats * queries.size();
        double indexMicros = std::chrono::duration<double, std::micro>(endIndex - startIndex).count() / totalQueries;
        double linearMicros = std::chrono::duration<double, std::micro>(endLinear - startLinear).count() / totalQueries;
        std::cout << "    [timing] " << docCounts[c] << " docs: search " << indexMicros
                  << " us/query, linear_search " << linearMicros << " us/query\n";
    }
}

int main(int argc, char** argv) { return mt::run_all(argc, argv); }
