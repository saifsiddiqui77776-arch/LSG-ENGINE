#include "VirtualViews.h"
#include "SlateStyle.h"

#include <unordered_set>

namespace LSG::Slate {
void SListView::SetItems(std::vector<FListItem> Values) {
    CheckThread(); Items = std::move(Values);
    for (auto& R : Rows) R.Index = std::numeric_limits<std::size_t>::max();
    ClampOffset(); Invalidate();
}
void SListView::SetRowFactory(std::function<FWidget()> InFactory, std::function<void(FWidget, const FListItem&)> InUpdate) {
    CheckThread(); for (auto& R : Rows) Orphan(R.Widget); Rows.clear();
    Factory = std::move(InFactory); UpdateRow = std::move(InUpdate); Invalidate();
}
void SListView::SetRowHeight(float Value) { CheckThread(); RowHeight = std::max(1.0f, FiniteNonnegative(Value)); ClampOffset(); Invalidate(); }
void SListView::ClampOffset() {
    const auto Count = (Items.size() + ColumnCount - 1) / ColumnCount;
    Offset = std::clamp(Offset, 0.0f, std::max(0.0f, static_cast<float>(Count) * RowHeight - Geometry.Bounds.H));
}
void SListView::SetScrollOffset(float Value) { CheckThread(); Offset = FiniteNonnegative(Value); ClampOffset(); Invalidate(); }
std::vector<FWidget> SListView::CollectRows() const {
    std::vector<FWidget> Result; Result.reserve(Rows.size());
    for (const auto& Row : Rows) Result.push_back(Row.Widget);
    return Result;
}
void SListView::ArrangeRows() {
    ClampOffset();
    FirstVisible = static_cast<std::size_t>(Offset / RowHeight) * ColumnCount;
    // Geometry is bounded by the application viewport; cap arithmetic before casting.
    const auto VisibleLines = static_cast<std::size_t>(std::min(100000.0f, std::ceil(Geometry.Bounds.H / RowHeight))) + 2;
    const auto Count = std::min(Items.size() - std::min(FirstVisible, Items.size()), VisibleLines * ColumnCount);
    while (Rows.size() > Count) { Orphan(Rows.back().Widget); Rows.pop_back(); }
    while (Rows.size() < Count) {
        FWidget Child = Factory ? Factory() : std::make_shared<STextBlock>();
        if (!Adopt(Child)) break;
        Rows.push_back({Child, std::numeric_limits<std::size_t>::max()}); ++CreatedRows;
    }
    for (std::size_t I = 0; I < Rows.size(); ++I) {
        auto& Row = Rows[I]; const auto Index = FirstVisible + I;
        if (Row.Index != Index) {
            Row.Index = Index;
            if (UpdateRow) UpdateRow(Row.Widget, Items[Index]);
            else if (!Factory) {
                const auto& Item = Items[Index];
                std::string Label(std::min<std::size_t>(Item.Depth, 64) * 2, ' ');
                if (Item.bHasChildren) Label += Item.bExpanded ? "- " : "+ ";
                Label += Item.Label;
                std::static_pointer_cast<STextBlock>(Row.Widget)->SetText(std::move(Label));
            }
            Row.Widget->Prepass();
        }
        const float Width = Geometry.Bounds.W / static_cast<float>(ColumnCount);
        const auto Line = Index / ColumnCount;
        FRect B{Geometry.Bounds.X + static_cast<float>(Index % ColumnCount) * Width,
                Geometry.Bounds.Y + static_cast<float>(Line) * RowHeight - Offset, Width, RowHeight};
        Row.Widget->Arrange({B, Geometry.Clip.Intersect(B), Geometry.Scale});
    }
}
void SListView::PaintRows(FDrawList& Out) const {
    AddRect(Out, Geometry.Bounds, FSlateStyleSet::Get().Color("panel"));
    for (const auto& R : Rows) if (R.Index < Items.size() && Items[R.Index].Id == SelectedId)
        AddRect(Out, R.Widget->GetGeometry().Bounds, FSlateStyleSet::Get().Color("accent"));
}
void SListView::Select(std::size_t I) {
    if (I >= Items.size()) return;
    SelectedId = Items[I].Id; Invalidate(); if (OnSelectionChanged) OnSelectionChanged(SelectedId);
}
FReply SListView::HandleList(const FUIEvent& E) {
    if (E.Type == EEventType::Wheel) { SetScrollOffset(Offset - E.WheelDelta * RowHeight * 3); return FReply::Handled(); }
    if (E.Type == EEventType::PointerDown) { bDragging = true; bMoved = false; StartY = LastY = E.Position.Y; return FReply::Handled().CapturePointer().SetFocus(); }
    if (E.Type == EEventType::PointerMove && bDragging) {
        if (std::abs(E.Position.Y - StartY) > 4) bMoved = true;
        SetScrollOffset(Offset + LastY - E.Position.Y); LastY = E.Position.Y; return FReply::Handled();
    }
    if (E.Type == EEventType::PointerUp && bDragging) {
        bDragging = false;
        if (!bMoved && Geometry.Clip.Contains(E.Position)) {
            const auto Line = static_cast<std::size_t>((E.Position.Y - Geometry.Bounds.Y + Offset) / RowHeight);
            const auto Column = static_cast<std::size_t>(std::max(0.0f, E.Position.X - Geometry.Bounds.X) / std::max(1.0f, Geometry.Bounds.W / static_cast<float>(ColumnCount)));
            Activate(Line * ColumnCount + std::min(Column, ColumnCount - 1));
        }
        return FReply::Handled().ReleasePointer();
    }
    if (E.Type == EEventType::PointerCancel) { bDragging = false; return FReply::Handled().ReleasePointer(); }
    if (E.Type == EEventType::KeyDown && !Items.empty()) {
        auto It = std::find_if(Items.begin(), Items.end(), [this](const auto& Item) { return Item.Id == SelectedId; });
        std::size_t I = It == Items.end() ? 0 : static_cast<std::size_t>(It - Items.begin());
        if (E.Key == EKey::Enter || E.Key == EKey::Space) { Activate(I); return FReply::Handled(); }
        if (E.Key == EKey::Down) I = std::min(I + ColumnCount, Items.size() - 1);
        else if (E.Key == EKey::Up) I = I >= ColumnCount ? I - ColumnCount : 0;
        else if (E.Key == EKey::Home) I = 0;
        else if (E.Key == EKey::End) I = Items.size() - 1;
        else return {};
        Select(I);
        const float Top = static_cast<float>(I / ColumnCount) * RowHeight;
        if (Top < Offset) SetScrollOffset(Top);
        else if (Top + RowHeight > Offset + Geometry.Bounds.H) SetScrollOffset(Top + RowHeight - Geometry.Bounds.H);
        return FReply::Handled();
    }
    return {};
}
bool STreeView::SetTree(std::vector<FTreeItem> Values, std::vector<std::uint64_t> RootIds) {
    CheckThread();
    std::unordered_map<std::uint64_t, FTreeItem> NewNodes;
    for (auto& Node : Values) if (!NewNodes.emplace(Node.Id, std::move(Node)).second) return false;
    // A tree has one owner per node, no missing edges, cycles or unreachable nodes.
    std::unordered_set<std::uint64_t> Seen;
    auto Pending = RootIds;
    while (!Pending.empty()) {
        const auto Id = Pending.back(); Pending.pop_back();
        auto It = NewNodes.find(Id);
        if (It == NewNodes.end() || !Seen.insert(Id).second) return false;
        Pending.insert(Pending.end(), It->second.Children.begin(), It->second.Children.end());
    }
    if (Seen.size() != NewNodes.size()) return false;
    Nodes = std::move(NewNodes); Roots = std::move(RootIds); Expanded.clear(); Rebuild(); return true;
}
void STreeView::Rebuild() {
    std::vector<FListItem> Flat;
    std::vector<std::pair<std::uint64_t, std::size_t>> Stack;
    for (auto It = Roots.rbegin(); It != Roots.rend(); ++It) Stack.emplace_back(*It, 0);
    while (!Stack.empty()) {
        auto [Id, Depth] = Stack.back(); Stack.pop_back();
        const auto& Node = Nodes.at(Id); const bool bOpen = IsExpanded(Id);
        Flat.push_back({Id, Node.Label, Depth, !Node.Children.empty(), bOpen});
        if (bOpen) for (auto It = Node.Children.rbegin(); It != Node.Children.rend(); ++It) Stack.emplace_back(*It, Depth + 1);
    }
    SetItems(std::move(Flat));
}
bool STreeView::IsExpanded(std::uint64_t Id) const { auto It = Expanded.find(Id); return It != Expanded.end() && It->second; }
void STreeView::SetExpanded(std::uint64_t Id, bool bValue) {
    CheckThread(); if (!Nodes.contains(Id) || IsExpanded(Id) == bValue) return;
    Expanded[Id] = bValue; Rebuild();
}
void STreeView::ActivateTree(std::size_t I) {
    if (I >= Items.size()) return;
    const auto Id = Items[I].Id; SListView::Activate(I);
    SetExpanded(Id, !IsExpanded(Id));
}
FReply STreeView::HandleTree(const FUIEvent& E) {
    if (E.Type == EEventType::KeyDown && (E.Key == EKey::Left || E.Key == EKey::Right)) {
        SetExpanded(GetSelectedId(), E.Key == EKey::Right); return FReply::Handled();
    }
    return SListView::OnEvent(E);
}
void STileView::ArrangeTiles() {
    ColumnCount = static_cast<std::size_t>(std::clamp(std::floor(Geometry.Bounds.W / TileWidth), 1.0f, 10000.0f));
    SListView::OnArrange();
}
} // namespace LSG::Slate
