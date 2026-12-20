// SmartRoute V2.3 - PlanComparator.h
// Owner: N5. Thu tu so sanh lich (tai lieu 03 muc 04).
#pragma once
#include <string>
#include <vector>
#include "sr/Common.h"
#include "sr/Request.h"

namespace sr {

struct PlanKey {
    long long q = 0;                 // tong diem quy doi
    Minute totalMin = 0;             // Route::minutes()
    Money budgetUsed = 0;            // Route::budgetUsed()
    std::vector<std::string> ids;    // theo thu tu ghe
    std::vector<std::string> meals;  // cung do dai ids, "" cho luot thuong
    double distanceMeters = 0;
};

struct PlanComparator {
    // RATING/BALANCED: q lon hon -> totalMin nho hon -> budgetUsed nho hon -> ids nho hon (tu dien) -> meals nho hon.
    // COST: budgetUsed nho hon -> q lon hon -> totalMin nho hon -> ids -> meals.
    // Hai khoa giong het nhau -> false ca hai chieu (T35).
    static bool isBetter(const PlanKey& a, const PlanKey& b, PolicyKind p) noexcept;
};

}  // namespace sr
