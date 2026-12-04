// src/skills/skill_index.cpp — YOU IMPLEMENT. Spec §6.3.

#include "skills/skill_index.h"
#include "util/min_heap.h"
#include "util/text.h"

#include <utility>

struct WorseScore {
    bool operator()(const std::pair<std::size_t, std::size_t>& a,
                    const std::pair<std::size_t, std::size_t>& b) const {
        if (a.first != b.first) {
            return a.first < b.first; // this makes a lower score count as worse
        }
        else {
            return a.second > b.second; // this makes the larger doc id worse when scores tie
        }
    }
};

void SkillIndex::add(std::size_t doc_id, std::string_view text) {
    // TODO
    // Clue: use unique_tokens(text), not tokenize(text): a word that appears
    // twice in one document must post its doc_id only once.
    std::vector<std::string> words = unique_tokens(text);
    for (std::size_t i = 0; i < words.size(); i++) {
        postings_[words[i]].push_back(doc_id); // uses graph slides adjacency list idea, each word keeps a list of the docs it points to
    }
}

const std::vector<std::size_t>* SkillIndex::postings(std::string_view word) const {
    // TODO
    // Clue: the map's keys are std::string, so find(word) with a
    // string_view does not compile in C++17: use find(std::string(word)).
    // Return the address of the vector inside the map (&it->second).
    if (postings_.find(std::string(word)) == postings_.end()) { // uses zybooks hashget, returns null when the key is not found
        return nullptr;
    }
    return &postings_.find(std::string(word))->second;
}

std::size_t SkillIndex::word_count() const noexcept {
    // TODO
    return postings_.size();
}

std::vector<std::size_t> SkillIndex::search(std::string_view query, std::size_t k) const {
    // TODO: score documents using only the posting lists of the query's
    // words, then rank with top_k().
    // Clues:
    //  * Count with  std::unordered_map<std::size_t, std::size_t> score;
    //    walking the posting list of each word of unique_tokens(query)
    //    (a repeated query word counts once).
    //  * Put (score, doc_id) pairs in a vector and call top_k with a
    //    comparator meaning "a is WORSE than b": lower score is worse; with
    //    equal scores the LARGER doc_id is worse.
    //  * Don't copy the lambda in skill_index_linear.cpp: that one is a
    //    std::sort order ("a comes first"), the opposite direction.
    std::vector<std::size_t> result;
    if (k == 0) {
        return result;
    }
    std::vector<std::string> words = unique_tokens(query);
    std::unordered_map<std::size_t, std::size_t> score;
    std::vector<std::size_t> docList; // this remembers each matching doc once so the scores can be looped by index
    for (std::size_t i = 0; i < words.size(); i++) {
        const std::vector<std::size_t>* list = postings(words[i]);
        if (list == nullptr) {
            continue;
        }
        for (std::size_t j = 0; j < list->size(); j++) {
            std::size_t doc = (*list)[j];
            if (score.find(doc) == score.end()) {
                score[doc] = 0;
                docList.push_back(doc);
            }
            score[doc] = score[doc] + 1;
        }
    }
    std::vector<std::pair<std::size_t, std::size_t>> candidates;
    for (std::size_t i = 0; i < docList.size(); i++) {
        candidates.push_back(std::pair<std::size_t, std::size_t>(score[docList[i]], docList[i]));
    }
    std::vector<std::pair<std::size_t, std::size_t>> best = top_k(candidates, k, WorseScore()); // uses zybooks min heap through top_k to keep only the k best
    for (std::size_t i = 0; i < best.size(); i++) {
        result.push_back(best[i].second);
    }
    return result;
}
