// SmartRoute V2.3 - Scoring.h
// Owner: N6. Strategy cham diem (MC3). Diem chi phu thuoc Place, khong phu thuoc thoi gian di.
#pragma once
#include <memory>
#include <string>
#include "sr/Place.h"
#include "sr/Request.h"

namespace sr {

// Bat bien: khong sua Place. Diem huu han trong (0,1] tren mien hop le.
class ScoringPolicy {
public:
    virtual ~ScoringPolicy() = default;
    // Tra ve gia tri huu han trong (0, 1]. Place phai da qua kiem tra gia (co price neu policy can).
    virtual double score(const Place& p) const = 0;
    virtual std::string name() const = 0;  // "RATING" | "BALANCED" | "COST"
};

// R = max(0.05, rating/5.0); thieu rating -> 0.05.
class RatingPolicy final : public ScoringPolicy {
public:
    double score(const Place& p) const override;
    std::string name() const override { return "RATING"; }
};
// C = 1.0 / (1.0 + expected/50000.0) voi expected la DON GIA theo nguoi. Thieu gia -> InvalidInput.
class CostPolicy final : public ScoringPolicy {
public:
    double score(const Place& p) const override;
    std::string name() const override { return "COST"; }
};
// (R + C) / 2.
class BalancedPolicy final : public ScoringPolicy {
public:
    double score(const Place& p) const override;
    std::string name() const override { return "BALANCED"; }
};

std::unique_ptr<ScoringPolicy> makePolicy(PolicyKind k);

// q = max(1, llround(score * 1'000'000)). score khong huu han hoac ngoai (0,1] -> InvalidInput.
// Python: max(1, floor(score * 1_000_000 + 0.5)).
long long quantize(double score);
constexpr long long kScoreUnits = 1'000'000;  // JSON "score_units"

}  // namespace sr
