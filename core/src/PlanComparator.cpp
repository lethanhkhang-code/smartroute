// SmartRoute V2.3 - PlanComparator.cpp (Owner: N5) - DA CAI DAT, port tu p0_tests V2.2
#include "sr/PlanComparator.h"

namespace sr {

bool PlanComparator::isBetter(const PlanKey& a, const PlanKey& b, PolicyKind p) noexcept {
    // COST uu tien chi phi. Khi hoa, thu tu ID va ma bua giu ket qua xac dinh.
    if (p == PolicyKind::Cost && a.budgetUsed != b.budgetUsed) return a.budgetUsed < b.budgetUsed;
    if (a.q != b.q) return a.q > b.q;
    if (a.totalMin != b.totalMin) return a.totalMin < b.totalMin;
    if (a.budgetUsed != b.budgetUsed) return a.budgetUsed < b.budgetUsed;
    if (a.ids != b.ids) return a.ids < b.ids;
    return a.meals < b.meals;
}

}  // namespace sr
