// src/policy/policy_chain.cpp — YOU IMPLEMENT. Spec §5.3.

#include "policy/policy_chain.h"

#include <utility>

bool PolicyChain::add(std::unique_ptr<Policy> child) {
    // TODO
    // Clue: a unique_ptr cannot be copied. Check for nullptr first, then
    // children_.push_back(std::move(child)). Plain push_back(child) gives a
    // long error mentioning "use of deleted function unique_ptr(const unique_ptr&)".
    if (child==nullptr) { // this rejects a null child so nothing is added
        return false;
    }
    children_.push_back(std::move(child)); // uses inheritance slides is-a, any derived policy can be stored as a policy pointer
    return true;
}

std::size_t PolicyChain::size() const noexcept { return children_.size(); }

Decision PolicyChain::evaluate(const CommandRequest& req) {
    // TODO
    // Clues:
    //  * Handle the empty chain before the loop (Deny, policy "chain").
    //  * Loop with  for (const auto& child : children_)  (the & matters:
    //    unique_ptr can't be copied) and call child->evaluate(req).
    //  * Don't keep a "most restrictive so far" maximum: that returns the
    //    LAST Ask. Instead: return a Deny the moment you see one; remember
    //    only the FIRST Ask; after the loop return that Ask if there was one.
    //  * The enum is nested: write Decision::Kind::Deny, not Deny or
    //    Decision::Deny.
    if (children_.empty()) {
        return Decision::deny("no policies in the chain, denied by default", name()); // this denies by default when the chain is empty
    }

    bool foundAsk = false;
    Decision firstAsk;
    for (std::size_t i = 0; i < children_.size(); i++) {
        Decision result = children_[i]->evaluate(req); // base class pointer calls each child's own virtual evaluate
        if (result.kind == Decision::Kind::Deny) {
            return result; // this stops at the first deny so later policies are not run
        }
        else if (result.kind == Decision::Kind::Ask) {
            if (!foundAsk) { // this remembers only the first ask
                firstAsk = result;
                foundAsk = true;
            }
        }
    }

    if (foundAsk) {
        return firstAsk;
    }

    else {
        return Decision::allow("every policy in the chain allowed it", name()); // uses inheritance slides, the chain is-a policy so it can be nested in another chain
    }
}
