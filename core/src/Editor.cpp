#include "sr/manual/Editor.h"
#include <utility>

namespace sr::manual {
namespace {
bool sameTrip(const Trip& a, const Trip& b) {
    if (bool(a.destination)!=bool(b.destination) || a.destinationLabel!=b.destinationLabel ||
        (a.destination && *a.destination!=*b.destination)) return false;
    return a.title == b.title && a.date == b.date && a.startLabel == b.startLabel &&
           a.transport == b.transport && !(a.start != b.start) &&
           a.departure == b.departure && a.deadline == b.deadline &&
           a.maxWait == b.maxWait && a.people == b.people && a.budget == b.budget && a.note == b.note;
}

bool sameDraft(const Draft& a, const Draft& b) {
    if (a.count != b.count || !sameTrip(a.trip, b.trip)) return false;
    for (std::size_t i = 0; i < a.count; ++i) {
        const Stop& x = a.stops[i];
        const Stop& y = b.stops[i];
        if (x.id != y.id || x.visit != y.visit || x.estimate != y.estimate || x.meal != y.meal || x.note != y.note)
            return false;
    }
    return true;
}

void change(Draft& d, const Edit& e) {
    const std::size_t i = e.index;
    if (e.action == Action::SetTrip) {
        d.trip = e.trip;
        return;
    }
    if (e.action == Action::Add) {
        if (i > d.count || d.count >= kCapacity) throw InvalidInput("add position");
        for (std::size_t j = d.count; j > i; --j) d.stops[j] = d.stops[j-1];
        d.stops[i] = e.stop;
        ++d.count;
        return;
    }
    if (i >= d.count) throw InvalidInput("stop position");
    switch (e.action) {
    case Action::Remove:
        for (std::size_t j = i+1; j < d.count; ++j) d.stops[j-1] = d.stops[j];
        --d.count;
        d.stops[d.count] = Stop{};
        break;
    case Action::Move: {
        if (e.to >= d.count) throw InvalidInput("move destination");
        // to la vi tri cuoi, khong tru mot khi di sang phai.
        Stop selected = d.stops[i];
        for (std::size_t j = i; j < e.to; ++j) d.stops[j] = d.stops[j+1];
        for (std::size_t j = i; j > e.to; --j) d.stops[j] = d.stops[j-1];
        d.stops[e.to] = selected;
        break;
    }
    case Action::Replace: d.stops[i] = e.stop; break;
    case Action::SetVisit: d.stops[i].visit = e.stop.visit; break;
    case Action::SetPrice: d.stops[i].estimate = e.stop.estimate; break;
    case Action::SetNote: d.stops[i].note = e.stop.note; break;
    default: throw InvalidInput("unknown edit");
    }
}

// LIFO: sao chep truoc cac buoc co the loi, sau do moi doi nhap.
bool restore(Stack<Draft>& from, Stack<Draft>& to, Draft& current) {
    if (from.empty()) return false;
    Draft next = from.top();
    to.push(current);
    from.pop();
    current = std::move(next);
    return true;
}
}

void ItineraryEditor::apply(const Edit& edit) {
    Draft next = draft_;
    change(next, edit);
    next.validateShape();
    if (sameDraft(next, draft_)) return;
    undo_.push(draft_);
    draft_ = std::move(next);
    redo_.clear();
}

bool ItineraryEditor::undo() { return restore(undo_, redo_, draft_); }
bool ItineraryEditor::redo() { return restore(redo_, undo_, draft_); }
} // namespace sr::manual
