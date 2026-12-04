// src/policy/policies.cpp — YOU IMPLEMENT. Spec §5.2.

#include "policy/policies.h"

#include <utility>

AllowlistPolicy::AllowlistPolicy(const std::vector<std::string>& programs) {
    // TODO: copy the names into programs_ (an std::unordered_set).
    // Clue: sets use insert(x), not push_back(x). One-liner: in the member
    // initializer list,  programs_(programs.begin(), programs.end()).
    for (std::size_t i = 0; i < programs.size(); i++) {
        programs_.insert(programs[i]); // this adds each allowed program name to the set
    }
}
Decision AllowlistPolicy::evaluate(const CommandRequest& req) { // uses inheritance slides, overrides the virtual evaluate from the policy base class
    // TODO
    // Clue: test membership with  programs_.count(x) > 0  or
    // programs_.find(x) != programs_.end().  (contains() is C++20; this
    // project is C++17.)  Build results with Decision::allow(reason, name())
    // and Decision::deny(reason, name()). Any non-empty reason is fine;
    // naming the program ("'rm' is not on the allowlist") helps the user.
    if (programs_.count(req.program) > 0) {
        return Decision::allow("'" +req.program + "' is on the allowlist", name());
    }

    else {
        return Decision::deny("'" +req.program+ "' is not on the allowlist", name());
    }
}

ArgumentPatternPolicy::ArgumentPatternPolicy(std::vector<std::string> patterns)
    : patterns_(std::move(patterns)) {}

Decision ArgumentPatternPolicy::evaluate(const CommandRequest& req) {
    // TODO: search req.command_line() for each pattern.
    // Clue: std::string::find returns std::string::npos when it finds
    // nothing, NOT 0 or false. "if (line.find(p))" is true for almost
    // everything. Compare with npos.
    // Clue: skip empty patterns: every string "contains" the empty string.
    std::string line = req.command_line();
    for (std::size_t i = 0; i <patterns_.size(); i++) {
        if (patterns_[i].empty()) { // this skips empty patterns since every string contains them
            continue;

        }
        if (line.find(patterns_[i]) != std::string::npos) { // this checks if the pattern shows up anywhere in the command
            return Decision::deny("command contains blocked pattern '" + patterns_[i] + "'", name());
        }
    }
    return Decision::allow("no blocked patterns found", name());
}

ConfirmPolicy::ConfirmPolicy(const std::vector<std::string>& programs) {
    // TODO
    for (std::size_t i = 0; i < programs.size(); i++) {
        programs_.insert(programs[i]);
    }

}

Decision ConfirmPolicy::evaluate(const CommandRequest& req) {
    // TODO: Decision::ask(...) for listed programs, Decision::allow(...) otherwise.
    if (programs_.count(req.program) > 0) {
        return Decision::ask("'" + req.program + "' needs confirmation", name()); // this asks the user before running a listed program
    }
    else{

        return Decision::allow("'" + req.program + "'doesnt need confirmation", name());
    }
}

RateLimitPolicy::RateLimitPolicy(std::size_t max_commands, double window_seconds, const Clock& clock)
    : max_(max_commands), window_(window_seconds), clock_(clock) {}

Decision RateLimitPolicy::evaluate(const CommandRequest& req) {
    // TODO: drop timestamps that left the window, then decide.
    // Clues, in order:
    //  1. now = clock_.now_seconds().
    //  2. While the queue is NOT empty and its front timestamp has left the
    //     window, pop it. A timestamp s is still INSIDE when now - s < window_,
    //     so it has left when now - s >= window_ (exactly window_ seconds old
    //     counts as gone). Calling front() on an empty queue is undefined
    //     behavior (UBSan says "misaligned address"): check empty() first.
    //  3. If the queue already holds max_ timestamps: Deny, and do NOT push.
    //  4. Otherwise push(now) and Allow. Only allowed requests are recorded.
    (void)req; //for some reaons fails without this line??

    double now = clock_.now_seconds();
    while (!times_.empty() &&  now - times_.front() >= window_) { // uses same algo from zybooks queue empty and peek to check the oldest time
        times_.pop(); // removes the oldest time from the front
    }
    if (times_.size() >=max_) {
        return Decision::deny("rate limit reached: at most " + std::to_string(max_) + " commands per " + std::to_string(window_) + " seconds", name());
    }
    else {
        times_.push(now); // adds the newest time to the end
        return Decision::allow("under the rate limit", name());
    }

}

std::size_t RateLimitPolicy::tracked() const noexcept { return times_.size(); }
