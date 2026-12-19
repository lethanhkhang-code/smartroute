// SmartRoute V2.3 - Scoring.cpp (Owner: N6) - DA CAI DAT, port tu p0_tests V2.2 (N6 review)
#include "sr/Scoring.h"
#include <algorithm>
#include <cmath>

namespace sr {

double RatingPolicy::score(const Place& p) const { return std::max(0.05, p.rating().value_or(0.0) / 5.0); }

double CostPolicy::score(const Place& p) const {
    if (!p.price()) throw InvalidInput("CostPolicy: place " + p.id() + " has no price");
    return 1.0 / (1.0 + static_cast<double>(p.price()->expected) / 50000.0);
}

double BalancedPolicy::score(const Place& p) const { return (RatingPolicy{}.score(p) + CostPolicy{}.score(p)) / 2.0; }

std::unique_ptr<ScoringPolicy> makePolicy(PolicyKind k) {
    switch (k) {
        case PolicyKind::Rating: return std::make_unique<RatingPolicy>();
        case PolicyKind::Balanced: return std::make_unique<BalancedPolicy>();
        case PolicyKind::Cost: return std::make_unique<CostPolicy>();
    }
    throw InvalidInput("unknown policy");
}

long long quantize(double score) {
    if (!std::isfinite(score) || score <= 0 || score > 1) throw InvalidInput("score must be in (0,1]");
    return std::max(1LL, std::llround(score * static_cast<double>(kScoreUnits)));
}

}  // namespace sr
