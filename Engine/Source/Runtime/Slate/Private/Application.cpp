#include "Application.h"
#include "SlateStyle.h"

namespace LSG::Slate {
namespace {
bool Hit(const FWidget& Widget, FVector2 P, std::vector<FWidget>& Path, bool bSlop = false) {
    auto Bounds = Widget->GetGeometry().Clip;
    if (bSlop && Widget->IsFocusable()) {
        Bounds = FSlateStyleSet::Get().HitBounds(Widget->GetGeometry().Bounds);
        if (auto Parent = Widget->GetParent()) Bounds = Bounds.Intersect(Parent->GetGeometry().Clip);
    }
    if (!Widget->IsEnabled() || Widget->GetVisibility() != EVisibility::Visible || !Bounds.Contains(P)) return false;
    Path.push_back(Widget);
    auto Children = Widget->GetChildren();
    const auto Popup = Widget->GetPopup();
    for (auto It = Children.rbegin(); It != Children.rend(); ++It) if (*It != Popup && Hit(*It, P, Path, bSlop)) return true;
    return true;
}
void TickTree(const FWidget& Widget, double Delta) {
    Widget->Tick(Delta);
    if (Widget->GetVisibility() == EVisibility::Collapsed) return;
    for (const auto& Child : Widget->GetChildren()) TickTree(Child, Delta);
}
void InvalidateTree(const FWidget& Widget) { Widget->Invalidate(); for (const auto& Child : Widget->GetChildren()) InvalidateTree(Child); }
void Focusables(const FWidget& Widget, std::vector<FWidget>& Out) {
    if (!Widget->IsEnabled() || Widget->GetVisibility() != EVisibility::Visible) return;
    if (Widget->IsFocusable()) Out.push_back(Widget);
    for (const auto& Child : Widget->GetChildren()) Focusables(Child, Out);
}
void PopupOwners(const FWidget& Widget, std::vector<FWidget>& Out) {
    if (Widget->GetVisibility() == EVisibility::Collapsed || Widget->GetVisibility() == EVisibility::Hidden) return;
    if (auto Modal = Widget->GetModalRoot()) { PopupOwners(Modal, Out); return; }
    if (auto P = Widget->GetPopup(); P && P->GetVisibility() == EVisibility::Visible && Widget->GetGeometry().Clip.W > 0 && Widget->GetGeometry().Clip.H > 0) Out.push_back(Widget);
    for (const auto& Child : Widget->GetChildren()) PopupOwners(Child, Out);
}
FWidget ModalOwner(const FWidget& Widget) {
    if (!Widget || Widget->GetVisibility() != EVisibility::Visible) return {};
    if (Widget->GetModalRoot()) return Widget;
    const auto Children = Widget->GetChildren();
    for (auto It = Children.rbegin(); It != Children.rend(); ++It) if (auto Owner = ModalOwner(*It)) return Owner;
    return {};
}
bool DescendsFrom(FWidget Widget, const FWidget& Ancestor) {
    for (auto P = Widget; P; P = P->GetParent()) if (P == Ancestor) return true;
    return false;
}
}
void FSlateApplication::SetRoot(FWidget Value) {
    if (Value) { Value->CheckThread(); if (Value->GetParent()) return; }
    CancelInput(); SetFocus({}); Root = std::move(Value);
}
bool FSlateApplication::IsAttached(const FWidget& Widget) const {
    if (!Widget || !Root) return false;
    auto P = Widget; while (P->GetParent()) P = P->GetParent(); return P == Root;
}
bool FSlateApplication::IsInteractive(const FWidget& Widget) const {
    if (!IsAttached(Widget) || !Widget->IsEnabled()) return false;
    if (auto Owner = ModalOwner(Root); Owner && !DescendsFrom(Widget, Owner->GetModalRoot()) && !DescendsFrom(Owner, Widget)) return false;
    for (auto P = Widget; P; P = P->GetParent()) if (P->GetVisibility() != EVisibility::Visible) return false;
    return true;
}
void FSlateApplication::Frame(FVector2 Size, double Delta, FDrawList& Out) {
    Out.clear(); if (!Root) return;
    Root->CheckThread();
    if (StyleRevision != FSlateStyleSet::Get().GetRevision()) { InvalidateTree(Root); StyleRevision = FSlateStyleSet::Get().GetRevision(); }
    if (auto C = Capture.lock(); C && !IsInteractive(C)) CancelInput();
    if (auto F = Focus.lock(); F && !IsInteractive(F)) SetFocus({});
    TickTree(Root, std::isfinite(Delta) && Delta >= 0 ? Delta : 0);
    Root->Prepass();
    FRect Bounds{0, 0, FiniteNonnegative(Size.X), FiniteNonnegative(Size.Y)};
    Root->Arrange({Bounds, Bounds, 1});
    std::vector<FWidget> Owners; PopupOwners(Root, Owners);
    for (const auto& Owner : Owners) Owner->ArrangePopup(Bounds);
    Root->Paint(Out);
    for (const auto& Owner : Owners) Owner->GetPopup()->Paint(Out);
}
void FSlateApplication::SetFocus(FWidget Widget) {
    if (Widget && (!IsInteractive(Widget) || !Widget->IsFocusable())) return;
    if (Focus.lock() == Widget) return;
    if (auto Old = Focus.lock()) Old->OnFocusChanged(false);
    Focus = Widget;
    if (Widget) {
        Widget->OnFocusChanged(true);
        const auto Bounds = Widget->GetGeometry().Bounds;
        for (auto Parent = Widget->GetParent(); Parent; Parent = Parent->GetParent()) Parent->BringIntoView(Bounds);
    }
}
std::vector<FWidget> FSlateApplication::PathTo(FWidget Widget) const {
    std::vector<FWidget> Path;
    for (auto P = std::move(Widget); P; P = P->GetParent()) Path.push_back(P);
    std::reverse(Path.begin(), Path.end());
    if (Path.empty() || Path.front() != Root) Path.clear();
    return Path;
}
std::vector<FWidget> FSlateApplication::HitTest(FVector2 P) const {
    std::vector<FWidget> Path;
    if (Root) {
        std::vector<FWidget> Owners; PopupOwners(Root, Owners);
        for (auto It = Owners.rbegin(); It != Owners.rend(); ++It) {
            std::vector<FWidget> PopupPath;
            if (Hit((*It)->GetPopup(), P, PopupPath)) return PathTo(PopupPath.back());
        }
        Hit(Root, P, Path);
        if (Path.empty() || !Path.back()->IsFocusable()) {
            std::vector<FWidget> Expanded;
            Hit(Root, P, Expanded, true);
            if (!Expanded.empty() && Expanded.back()->IsFocusable()) Path = std::move(Expanded);
        }
    }
    return Path;
}
void FSlateApplication::ApplyReply(const FWidget& Widget, const FReply& Reply) {
    if (Reply.bRelease) Capture.reset();
    if (!IsInteractive(Widget)) return;
    if (Reply.bCapture) {
        if (auto Previous = Capture.lock(); Previous && Previous != Widget) { FUIEvent Cancel; Cancel.Type = EEventType::PointerCancel; Previous->OnEvent(Cancel); }
        Capture = Widget;
    }
    if (Reply.bFocus) SetFocus(Widget);
}
bool FSlateApplication::Dispatch(const std::vector<FWidget>& Path, const FUIEvent& E) {
    for (const auto& Widget : Path) {
        if (!IsInteractive(Widget)) continue;
        const auto Reply = Widget->OnPreviewEvent(E); ApplyReply(Widget, Reply); if (Reply.bHandled) return true;
    }
    for (auto It = Path.rbegin(); It != Path.rend(); ++It) {
        const auto& Widget = *It;
        if (!IsInteractive(Widget)) continue;
        auto Reply = Widget->EventHandler ? Widget->EventHandler(E) : FReply{};
        if (!Reply.bHandled) Reply = Widget->OnEvent(E);
        ApplyReply(Widget, Reply); if (Reply.bHandled) return true;
    }
    return false;
}
bool FSlateApplication::Navigate(bool bReverse) {
    if (!Root) return false;
    const auto Owner = ModalOwner(Root);
    std::vector<FWidget> Widgets; Focusables(Owner ? Owner->GetModalRoot() : Root, Widgets);
    if (Widgets.empty()) return false;
    auto It = std::find(Widgets.begin(), Widgets.end(), Focus.lock());
    std::size_t Index = It == Widgets.end() ? (bReverse ? Widgets.size() - 1 : 0) :
        (static_cast<std::size_t>(It - Widgets.begin()) + (bReverse ? Widgets.size() - 1 : 1)) % Widgets.size();
    SetFocus(Widgets[Index]); return true;
}
bool FSlateApplication::RouteEvent(FUIEvent E) {
    if (!Root) return false;
    Root->CheckThread();
    if (auto C = Capture.lock(); C && !IsInteractive(C)) CancelInput();
    if (auto F = Focus.lock(); F && !IsInteractive(F)) SetFocus({});
    if (E.Type == EEventType::PointerCancel) { CancelInput(); return true; }
    if (E.Type == EEventType::PointerMove) {
        const auto New = HitTest(E.Position);
        for (const auto& Weak : HoverPath) if (auto Old = Weak.lock(); Old && std::find(New.begin(), New.end(), Old) == New.end()) Old->OnHoverChanged(false);
        HoverPath.clear();
        for (const auto& W : New) { if (!W->IsHovered()) W->OnHoverChanged(true); HoverPath.push_back(W); }
    }
    if (E.Type == EEventType::PointerDown) {
        std::vector<FWidget> Owners; PopupOwners(Root, Owners);
        for (const auto& Owner : Owners) Owner->OnOutsidePointerDown(E.Position);
    }
    if (E.Type == EEventType::KeyDown || E.Type == EEventType::KeyUp || E.Type == EEventType::Text) {
        if (E.Type == EEventType::KeyDown && E.Key == EKey::Escape && Drag) { CancelInput(); return true; }
        if (E.Type == EEventType::KeyDown && E.Key == EKey::Tab) return Navigate(E.bShift);
        auto Path = PathTo(Focus.lock());
        if (Path.empty()) Path = {Root};
        if (Dispatch(Path, E)) return true;
        if (ModalOwner(Root)) return true;
        return Commands && Commands->Process(E);
    }
    if (Drag && (E.Type == EEventType::PointerMove || E.Type == EEventType::PointerUp)) {
        const bool bDrop = E.Type == EEventType::PointerUp;
        E.Drag = Drag; const auto Path = HitTest(E.Position); const auto Target = Path.empty() ? FWidget{} : Path.back();
        if (DragTarget.lock() != Target) {
            if (auto Old = DragTarget.lock()) { E.Type = EEventType::DragLeave; Dispatch(PathTo(Old), E); }
            DragTarget = Target; E.Type = EEventType::DragEnter; Dispatch(Path, E);
        }
        E.Type = bDrop ? EEventType::Drop : EEventType::DragOver;
        const bool bHandled = Dispatch(Path, E);
        if (bDrop) { Drag.reset(); DragTarget.reset(); CancelInput(); }
        return bHandled;
    }
    const auto Captured = Capture.lock();
    return Dispatch(Captured ? PathTo(Captured) : HitTest(E.Position), E);
}
void FSlateApplication::CancelInput() {
    for (const auto& Weak : HoverPath) if (auto W = Weak.lock()) W->OnHoverChanged(false);
    HoverPath.clear();
    if (auto C = Capture.lock()) { FUIEvent E; E.Type = EEventType::PointerCancel; C->OnEvent(E); }
    Capture.reset();
    if (auto Target = DragTarget.lock()) { FUIEvent E; E.Type = EEventType::DragLeave; E.Drag = Drag; Target->OnEvent(E); }
    Drag.reset(); DragTarget.reset();
}
void FSlateApplication::BeginDrag(std::shared_ptr<FDragDropOperation> Operation) { Drag = std::move(Operation); DragTarget.reset(); }
} // namespace LSG::Slate
