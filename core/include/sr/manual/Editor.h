// N5. Luu snapshot ban nhap nho, khong sao chep kho dia diem.
#pragma once
#include "sr/manual/Stack.h"
#include "sr/manual/Types.h"
namespace sr::manual {
enum class Action { Add, Remove, Move, Replace, SetVisit, SetPrice, SetTrip, SetNote };
struct Edit { Action action; std::size_t index=0, to=0; Stop stop; Trip trip; };
class ItineraryEditor {
    Draft draft_;
    Stack<Draft> undo_,redo_;
public:
    explicit ItineraryEditor(const Draft& draft) : draft_(draft){draft_.validateShape();}
    const Draft& current() const noexcept {return draft_;}
    bool canUndo() const noexcept {return !undo_.empty();}
    bool canRedo() const noexcept {return !redo_.empty();}
    const Draft& historyTarget(bool undo) const {
        const Stack<Draft>& stack=undo ? undo_ : redo_;
        if (stack.empty()) return draft_;
        return stack.top();
    }
    void apply(const Edit& edit);
    bool undo();
    bool redo();
};
}
