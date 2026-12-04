# Final Project Design Log
**Author:** Shashank Kalkur · **P2 code used:** my own · **P3 code used:** my own
**Tools used:** I used Gemini/Claude to debug code structures when my code wouldn't compile and tests failed. I used Gemini for the design log, by providing it my design decisions and relevant code, and it helped me write the required sections in markdown.

## 1. LRU cache: why get and put are O(1)

The cache is an `unordered_map<Key, Node*>` plus my own doubly linked list,
with `head_` as the most recently used node and `tail_` as the least. Both
`get` and `put` are built from the two zyBook list algorithms, `removeNode`
and `prependNode`.

**(a) `get` hit on a middle node X** (P before it, S after it, H is the head):

1. `S->prev = P`
2. `P->next = S` (X is now unlinked; `head_` and `tail_` don't change)
3. `X->next = nullptr`, `X->prev = nullptr`
4. `X->next = H`
5. `H->prev = X`
6. `head_ = X`

**(b) `put` of a new key into a full cache** (V is the tail, P before it):

1. `P->next = nullptr`
2. `tail_ = P`
3. `V->next = nullptr`, `V->prev = nullptr`, then `map_.erase(V->key)` and `delete V`
4. `new Node N{key, value, nullptr, nullptr}`
5. `N->next = H`, `H->prev = N`, `head_ = N`
6. `map_[key] = N`

Neither list has a loop. Each step is a fixed number of pointer writes no
matter how many entries are in the cache, since the only lookup is the hash map, I get O(1) expected. So `get` and `put` are both O(1).

## 2. Heap and top_k

`top_k` keeps a min-heap of at most k items: the k largest seen so far, with
the smallest of those on top. For each of the n items, if the heap isn't full
it gets pushed, and if it beats the top, the top is popped and the item is
pushed. Each push or pop costs O(log k) because the heap never holds more than
k items, so the whole thing is O(n log k). Sorting everything is O(n log n).
Since k = 10 here, log k is about 3.3 vs. about 17 for log n.

Measured on 100,000 random numbers (`heap_topk_edges_and_timing`, sanitizer build):

| method | time |
|---|---|
| `top_k`, k = 10 | 7.5 ms |
| `std::sort` | 81.7 ms |

`top_k` was about 11 times faster, and the test checks that both give the
same 10 numbers.

## 3. BST height

From `bst_remove_cases_and_height`:

| insert order (ids 1..1000) | height |
|---|---|
| in order | **1000** |
| shuffled | **21** |

When ids come in increasing order, each new id is bigger than everything
already in the tree, so it always goes to the right. Every node ends up with
only a right child and the tree is really a linked list. `find` then has to
walk down one level per record, so it is O(n), up to 1000 comparisons instead
of about 21. This matters in the real program, because `MemoryStore` hands out
ids with `next_id_++`, so memories are always inserted in sorted order, which
is the worst case. The fix is a self-balancing tree such as an AVL tree, which
rotates after inserts and removes to keep the height close to logn (never
more than about 14 for 1000 records, instead of 1000).

## 4. Three colors in DFS

White means not visited yet, gray means it's on the current DFS path, and
black means it's finished. A cycle only exists if an edge leads back to a
**gray** node, because that node is an ancestor on the current path. Reaching
a **black** node just means it was already loaded through another route.

With only visited / not visited, those two cases look the same. Take the
diamond from `graph_order_and_cycle_message`:

```
a -> b,  a -> c,  b -> d,  c -> d
```

DFS goes a, b, d. Then d finishes, b finishes, and it moves on to c. The edge
c -> d reaches d, which is visited, so a two-color DFS would report a cycle.
But d is black (finished), not gray, so with three colors it is skipped
correctly and the order comes out `d, b, c, a`.

## 5. Inverted index vs. linear scan

From `index_postings_once_and_timing` (average over 400 queries, sanitizer build):

| documents | index (ms/query) | linear (ms/query) |
|---|---|---|
| 100 | 0.122 | 1.181 |
| 1,000 | 0.855 | 13.017 |
| 5,000 | 4.606 | 59.955 |

Both columns grow about linearly with the number of documents, but the index
is consistently 10 to 15 times faster. `linear_search` tokenizes every document
on every query. 

## 6. Threat model

The default chain blocks shell tricks like `;`, `|`, `&`, `` ` ``, `$(` and
redirects, plus `rm -rf` and `sudo`. It only allows 11 programs, asks the user
before `git`, `make`, `g++` and `python3`, and allows at most 5 commands per
minute. It does **not** protect against what an allowed program can do once it
runs. `python3 -c "..."` can run any code it wants (delete files, open network
connections) as long as the code avoids the blocked characters, and `make` can
run whatever the Makefile says. After the user says yes once, the policy has no
control over what happens.

## 7. What I would design differently

I would make `MemoryIndex` an AVL tree instead of a plain BST. Section 3
shows that the program's own ids are always increasing, which is exactly the
case where a plain BST becomes a linked list. I didn't have time to add it,
because my insert and remove only walk down the tree. An AVL tree has to go back up after each change to update heights and rotate, so I think I would have needed to rewrite both as recursive functions.
