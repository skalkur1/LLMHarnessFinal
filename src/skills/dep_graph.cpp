// src/skills/dep_graph.cpp — YOU IMPLEMENT. Spec §6.2.

#include "skills/dep_graph.h"

#include <algorithm>
#include <queue>
#include <unordered_set>

bool DepGraph::add_node(const std::string& name) {
    // TODO


    if (requires_.find(name) != requires_.end()) { // find is used instead of [] so checking does not accidentally create the node
        return false;
    }
    requires_[name] = std::vector<std::string>(); // this creates an empty adjacency list for the new node
    return true;
}

bool DepGraph::add_edge(const std::string& from, const std::string& to) {
    // TODO


    if (requires_.find(from)==requires_.end()) { // only from has to exist, a missing to is allowed and reported later by order_from
        return false;
    }
    std::vector<std::string>& edges = requires_[from]; // reference so push_back changes the real list, not a copy
    for (std::size_t i = 0; i<edges.size(); i++) {
        if (edges[i] == to) { // this stops the same edge from being added twice
            return false;
        }
    }


    edges.push_back(to); // uses addedge, adds to to from's adjacency list
    required_by_[to].push_back(from); // this stores the reversed edge for the bfs in dependents
    return true;
}

bool DepGraph::has_node(const std::string& name) const {
    // TODO
    if (requires_.find(name) != requires_.end()) {
        return true;
    }
    else {
        return false;
    }
}

std::size_t DepGraph::node_count() const noexcept {
    // TODO

    return requires_.size(); // requires_ has one key per node, required_by_ is not used since it can hold missing skills
}

const std::vector<std::string>& DepGraph::requirements(const std::string& name) const {
    // TODO: return the stored list; for an unknown name return a reference
    // to an empty vector that outlives the call (e.g. a function-local
    // static const).
    static const std::vector<std::string> kNone; // static so the empty list still exists after the function returns
    if (requires_.find(name) == requires_.end()) {
        return kNone;
    }
    return requires_.find(name)->second; // uses graph slides getadjacentto, returns the node's adjacency list
}

bool DepGraph::order_from(const std::string& root, std::vector<std::string>* out,
                          std::string* error) const {
    // TODO: DFS with three colors (white / gray = on the current path /
    // black = finished). Spec §6.2 gives the exact error strings, and
    // Appendix D traces the diamond.
    // Clues:
    //  * Keep a vector<string> path of the gray nodes: push_back when a node
    //    turns gray, pop_back when it turns black. When an edge reaches a
    //    gray node x, the cycle is the part of path from x to the end, then
    //    x again. Check yourself with a>b, a>c, c>a: the answer is
    //    "cycle: a -> c -> a" (b is already finished and must not appear).
    //  * Append a node to *out when it turns BLACK (after its requirements),
    //    never when it turns gray.
    //  * Order of checks for each edge: missing node, then gray (cycle),
    //    then white (visit). Black: skip, that is not a cycle.
    //  * Separators are exactly " -> " (space, dash, greater-than, space).
    if (!has_node(root)) { // checked first since the dfs assumes every node it starts on exists
        *error = "unknown: " + root;
        return false;
    }
    out->clear();
    std::unordered_map<std::string, int> color; // three colors instead of a visited set so a cycle (gray) can be told apart from a diamond (black)
    std::vector<std::string> path; // keeps the gray nodes in order so the cycle message can be printed
    return recursiveDFS(root, color, path, out, error); // recursive version picked because the node is only finished after its loop ends
}

bool DepGraph::recursiveDFS(const std::string& currentV, std::unordered_map<std::string, int>& color,
                            std::vector<std::string>& path, std::vector<std::string>* out,
                            std::string* error) const {
    color[currentV] = 1; // uses zybooks recursivedfs, add currentv to visitedset (gray while on the path)
    path.push_back(currentV);
    const std::vector<std::string>& edges = requires_.find(currentV)->second;
    for (std::size_t i = 0; i < edges.size(); i++) {
        std::string adjV = edges[i];
        if (requires_.find(adjV) == requires_.end()) { // missing is checked before the colors, the spec gives this order
            *error = "missing: " + adjV + " (required by "+currentV + ")";
            return false;
        }

        int adjColor =0; // a node not in the map yet is white
        if (color.find(adjV) != color.end()) {
            adjColor = color[adjV];
        }

        if (adjColor == 1) {
            std::size_t start = 0;
            for (std::size_t j = 0; j < path.size(); j++) {
                if (path[j] == adjV) {
                    start = j;
                }
            }
            std::string cycle = "cycle: ";
            for (std::size_t j = start; j < path.size(); j++) { // this builds the cycle message from the gray node to the end of the path
                cycle = cycle + path[j] + " -> ";
            }
            cycle = cycle + adjV;
            *error = cycle;

            return false;

        }

        else if (adjColor == 0) { // black nodes fall through and are skipped, reaching a finished node twice is not a cycle
            if (!recursiveDFS(adjV, color, path, out, error)) { // uses zybopls recursivedfs on each adjacent vertex
                return false; // stop right away so the first problem found is the one reported
            }
        }

    }
    path.pop_back();
    color[currentV] = 2;
    out->push_back(currentV); // this adds the node only after all its requirements are done (post-order)
    return true;
}


std::vector<std::string> DepGraph::dependents(const std::string& name) const {
    // TODO: BFS over the reversed edges.
    // Clues:
    //  * Mark `name` itself as seen before you start, so a cycle can't add
    //    it to the result.
    //  * The order is by (distance, name). Easiest: sort each BFS level
    //    alphabetically before appending it. Sorting the whole result by
    //    name alone loses the nearest-first order.
    //  * std::queue<std::pair<std::string, int>> (node, distance) works, or
    //    process one level (a vector) at a time.

    std::vector<std::string> result;
    std::queue<std::string> frontierQueue; // uses zybooks graphbfs, frontierqueue and discoveredset
    std::unordered_set<std::string> discoveredSet;
    frontierQueue.push(name);
    discoveredSet.insert(name); // name is marked first so a cycle can not add it to its own dependents
    while (!frontierQueue.empty()) {
        std::vector<std::string> nextLevel;
        std::size_t levelSize = frontierQueue.size(); // one level at a time so every node in nextlevel is the same distance away
        for (std::size_t i = 0; i < levelSize; i++) {
            std::string currentVertex = frontierQueue.front();
            frontierQueue.pop();

            if (required_by_.find(currentVertex)== required_by_.end()) { // nothing requires this node, so it has no reversed edges
                continue;
            }

            const std::vector<std::string>& adjacent =required_by_.find(currentVertex)->second;
            for (std::size_t j = 0; j < adjacent.size(); j++) {
                if (discoveredSet.count(adjacent[j]) == 0) { //  graphbfs, only enqueue vertices not in discoveredset
                        discoveredSet.insert(adjacent[j]);
                        nextLevel.push_back(adjacent[j]);
                }
            }
        }
        std::sort(nextLevel.begin(),nextLevel.end()); // this puts names at the same distance in alphabetical order
        
        for (std::size_t i = 0; i < nextLevel.size(); i++) {
            result.push_back(nextLevel[i]);
            frontierQueue.push(nextLevel[i]);
            
        }
    }
    return result;
}
