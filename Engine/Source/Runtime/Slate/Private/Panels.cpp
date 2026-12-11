#include "Panels.h"

#include <numeric>

namespace LSG::Slate {
namespace {
FVector2 Padded(const FSlot& Slot) {
    if (Slot.Widget->GetVisibility() == EVisibility::Collapsed) return {};
    auto D = Slot.Widget->GetDesiredSize();
    return {D.X + Slot.Padding.Left + Slot.Padding.Right, D.Y + Slot.Padding.Top + Slot.Padding.Bottom};
}
void Align(float& Position, float& Size, float Desired, EAlignment Alignment) {
    if (Alignment == EAlignment::Fill) return;
    const float Remaining = std::max(0.0f, Size - Desired);
    if (Alignment == EAlignment::Center) Position += Remaining * 0.5f;
    if (Alignment == EAlignment::End) Position += Remaining;
    Size = std::min(Size, Desired);
}
}
bool SPanel::AddSlot(FSlot Slot) {
    CheckThread();
    if (Slot.Row < 0 || Slot.Column < 0 || Slot.Row > 4095 || Slot.Column > 4095 || !Adopt(Slot.Widget)) return false;
    Slot.Fill = FiniteNonnegative(Slot.Fill);
    Slots.push_back(std::move(Slot));
    Invalidate();
    return true;
}
void SPanel::ClearSlots() {
    CheckThread();
    for (auto& Slot : Slots) Orphan(Slot.Widget);
    Slots.clear();
    Invalidate();
}
std::vector<FWidget> SPanel::CollectChildren() const {
    std::vector<FWidget> Result;
    Result.reserve(Slots.size());
    for (const auto& Slot : Slots) Result.push_back(Slot.Widget);
    return Result;
}
void SPanel::ArrangeSlot(const FSlot& Slot, FRect Bounds) {
    if (Slot.Widget->GetVisibility() == EVisibility::Collapsed) Bounds.W = Bounds.H = 0;
    Bounds = Bounds.Inset(Slot.Padding);
    const auto Desired = Slot.Widget->GetDesiredSize();
    Align(Bounds.X, Bounds.W, Desired.X, Slot.Horizontal);
    Align(Bounds.Y, Bounds.H, Desired.Y, Slot.Vertical);
    Slot.Widget->Arrange({Bounds, Geometry.Clip.Intersect(Bounds), Geometry.Scale});
}
FVector2 SBox::MeasureBox() {
    const auto D = SCompoundWidget::ComputeDesiredSize();
    return {Size.X >= 0 ? Size.X : D.X + Padding.Left + Padding.Right,
            Size.Y >= 0 ? Size.Y : D.Y + Padding.Top + Padding.Bottom};
}
void SBox::ArrangeBox() {
    if (!Content) return;
    auto B = Geometry.Bounds.Inset(Padding);
    Content->Arrange({B, Geometry.Clip.Intersect(B), Geometry.Scale});
}
FVector2 SLinearBox::MeasureLinear() {
    FVector2 D;
    for (const auto& Slot : Slots) {
        const auto S = Padded(Slot);
        if (bHorizontal) { D.X += S.X; D.Y = std::max(D.Y, S.Y); }
        else { D.Y += S.Y; D.X = std::max(D.X, S.X); }
    }
    return D;
}
void SLinearBox::ArrangeLinear() {
    float Fixed = 0, Weight = 0;
    for (const auto& Slot : Slots) {
        if (Slot.Widget->GetVisibility() == EVisibility::Collapsed) continue;
        const auto D = Padded(Slot);
        if (Slot.Fill > 0) Weight += Slot.Fill;
        else Fixed += bHorizontal ? D.X : D.Y;
    }
    const float Available = std::max(0.0f, (bHorizontal ? Geometry.Bounds.W : Geometry.Bounds.H) - Fixed);
    float Position = bHorizontal ? Geometry.Bounds.X : Geometry.Bounds.Y;
    for (const auto& Slot : Slots) {
        if (Slot.Widget->GetVisibility() == EVisibility::Collapsed) { ArrangeSlot(Slot, {}); continue; }
        const auto D = Padded(Slot);
        const float Extent = Slot.Fill > 0 && Weight > 0 ? Available * Slot.Fill / Weight : (bHorizontal ? D.X : D.Y);
        auto B = Geometry.Bounds;
        if (bHorizontal) { B.X = Position; B.W = Extent; } else { B.Y = Position; B.H = Extent; }
        ArrangeSlot(Slot, B);
        Position += Extent;
    }
}
FVector2 SOverlay::MeasureOverlay() {
    FVector2 D;
    for (const auto& Slot : Slots) { const auto S = Padded(Slot); D.X = std::max(D.X, S.X); D.Y = std::max(D.Y, S.Y); }
    return D;
}
void SOverlay::ArrangeOverlay() { for (const auto& Slot : Slots) ArrangeSlot(Slot, Geometry.Bounds); }
void SGridPanel::MeasureTracks() {
    std::size_t C = 0, R = 0;
    for (const auto& Slot : Slots) { C = std::max(C, static_cast<std::size_t>(Slot.Column + 1)); R = std::max(R, static_cast<std::size_t>(Slot.Row + 1)); }
    Columns.assign(C, 0); Rows.assign(R, 0);
    for (const auto& Slot : Slots) { const auto D = Padded(Slot); Columns[Slot.Column] = std::max(Columns[Slot.Column], D.X); Rows[Slot.Row] = std::max(Rows[Slot.Row], D.Y); }
}
FVector2 SGridPanel::MeasureGrid() {
    MeasureTracks();
    return {std::accumulate(Columns.begin(), Columns.end(), 0.0f), std::accumulate(Rows.begin(), Rows.end(), 0.0f)};
}
void SGridPanel::ArrangeGrid() {
    MeasureTracks();
    const float CW = std::accumulate(Columns.begin(), Columns.end(), 0.0f), RH = std::accumulate(Rows.begin(), Rows.end(), 0.0f);
    for (const auto& Slot : Slots) {
        const float X = std::accumulate(Columns.begin(), Columns.begin() + Slot.Column, 0.0f);
        const float Y = std::accumulate(Rows.begin(), Rows.begin() + Slot.Row, 0.0f);
        const float SX = CW > 0 ? Geometry.Bounds.W / CW : 0, SY = RH > 0 ? Geometry.Bounds.H / RH : 0;
        ArrangeSlot(Slot, {Geometry.Bounds.X + X * SX, Geometry.Bounds.Y + Y * SY, Columns[Slot.Column] * SX, Rows[Slot.Row] * SY});
    }
}
void SScrollBox::SetScrollOffset(float Value) {
    CheckThread();
    const float Max = Content ? std::max(0.0f, Content->GetDesiredSize().Y - Geometry.Bounds.H) : 0;
    Offset = std::clamp(FiniteNonnegative(Value), 0.0f, Max);
    Invalidate();
}
void SScrollBox::Reveal(FRect Bounds) {
    if (Bounds.Y < Geometry.Bounds.Y) SetScrollOffset(Offset + Bounds.Y - Geometry.Bounds.Y);
    else if (Bounds.Y + Bounds.H > Geometry.Bounds.Y + Geometry.Bounds.H)
        SetScrollOffset(Offset + Bounds.Y + Bounds.H - Geometry.Bounds.Y - Geometry.Bounds.H);
}
void SScrollBox::ArrangeScroll() {
    if (!Content) return;
    Offset = std::clamp(Offset, 0.0f, std::max(0.0f, Content->GetDesiredSize().Y - Geometry.Bounds.H));
    auto B = Geometry.Bounds;
    B.Y -= Offset; B.H = std::max(B.H, Content->GetDesiredSize().Y);
    Content->Arrange({B, Geometry.Clip, Geometry.Scale});
}
FReply SScrollBox::HandleScroll(const FUIEvent& E) {
    if (E.Type == EEventType::Wheel) { SetScrollOffset(Offset - E.WheelDelta * 40); return FReply::Handled(); }
    if (E.Type == EEventType::PointerDown) { bDragging = true; StartY = LastY = E.Position.Y; return FReply::Handled().CapturePointer(); }
    if (E.Type == EEventType::PointerMove && bDragging) { SetScrollOffset(Offset + LastY - E.Position.Y); LastY = E.Position.Y; return FReply::Handled(); }
    if (E.Type == EEventType::PointerUp || E.Type == EEventType::PointerCancel) {
        bPotentialDrag = false;
        if (bDragging) { bDragging = false; return FReply::Handled().ReleasePointer(); }
    }
    return {};
}
FReply SScrollBox::PreviewScroll(const FUIEvent& E) {
    if (E.Type == EEventType::PointerDown) { bPotentialDrag = true; StartY = LastY = E.Position.Y; }
    if (E.Type == EEventType::PointerUp || E.Type == EEventType::PointerCancel) bPotentialDrag = false;
    if (E.Type == EEventType::PointerMove && bPotentialDrag && !bDragging && std::abs(E.Position.Y - StartY) > 8) {
        bDragging = true; SetScrollOffset(Offset + LastY - E.Position.Y); LastY = E.Position.Y;
        return FReply::Handled().CapturePointer();
    }
    return {};
}
void SSplitter::SetRatio(float Value) { CheckThread(); Ratio = std::isfinite(Value) ? std::clamp(Value, 0.05f, 0.95f) : 0.5f; Invalidate(); }
FVector2 SSplitter::MeasureSplitter() {
    FVector2 D;
    for (const auto& Slot : Slots) { auto S = Padded(Slot); D.X += S.X; D.Y = std::max(D.Y, S.Y); }
    return {D.X + 8, D.Y};
}
void SSplitter::ArrangeSplitter() {
    if (Slots.empty()) return;
    const auto B = Geometry.Bounds;
    const float Left = std::max(0.0f, B.W - 8) * Ratio;
    ArrangeSlot(Slots[0], {B.X, B.Y, Left, B.H});
    if (Slots.size() > 1) ArrangeSlot(Slots[1], {B.X + Left + 8, B.Y, std::max(0.0f, B.W - Left - 8), B.H});
    for (std::size_t I = 2; I < Slots.size(); ++I) ArrangeSlot(Slots[I], {});
}
void SSplitter::PaintSplitter(FDrawList& Out) const {
    const auto B = Geometry.Bounds;
    AddRect(Out, {B.X + std::max(0.0f, B.W - 8) * Ratio, B.Y, 8, B.H}, {0.35f, 0.38f, 0.42f, 1});
}
FReply SSplitter::PreviewSplitter(const FUIEvent& E) {
    const float Handle = Geometry.Bounds.X + std::max(0.0f, Geometry.Bounds.W - 8) * Ratio;
    if (E.Type == EEventType::PointerDown && E.Position.X >= Handle && E.Position.X < Handle + 8) {
        bDragging = true; return FReply::Handled().CapturePointer();
    }
    return {};
}
FReply SSplitter::HandleSplitter(const FUIEvent& E) {
    if (bDragging && E.Type == EEventType::PointerMove) { SetRatio((E.Position.X - Geometry.Bounds.X) / std::max(1.0f, Geometry.Bounds.W - 8)); return FReply::Handled(); }
    if (bDragging && (E.Type == EEventType::PointerUp || E.Type == EEventType::PointerCancel)) { bDragging = false; return FReply::Handled().ReleasePointer(); }
    return {};
}
FVector2 SWrapBox::MeasureWrap() {
    float X = 0, Y = 0, Line = 0, Width = 0;
    for (const auto& Slot : Slots) {
        const auto D = Padded(Slot);
        if (X > 0 && X + D.X > std::min(WrapWidth, AvailableWidth)) { Y += Line; X = Line = 0; }
        X += D.X; Line = std::max(Line, D.Y); Width = std::max(Width, X);
    }
    return {Width, Y + Line};
}
void SWrapBox::ArrangeWrap() {
    const float NewWidth = std::min(WrapWidth, Geometry.Bounds.W);
    if (AvailableWidth != NewWidth) { AvailableWidth = NewWidth; Invalidate(); }
    float X = 0, Y = 0, Line = 0;
    for (const auto& Slot : Slots) {
        const auto D = Padded(Slot);
        if (X > 0 && X + D.X > NewWidth) { Y += Line; X = Line = 0; }
        ArrangeSlot(Slot, {Geometry.Bounds.X + X, Geometry.Bounds.Y + Y, D.X, D.Y});
        X += D.X; Line = std::max(Line, D.Y);
    }
}
FVector2 SCanvas::MeasureCanvas() {
    FVector2 D;
    for (const auto& Slot : Slots) { D.X = std::max(D.X, Slot.Position.X + Slot.Size.X); D.Y = std::max(D.Y, Slot.Position.Y + Slot.Size.Y); }
    return D;
}
void SCanvas::ArrangeCanvas() {
    for (const auto& Slot : Slots) ArrangeSlot(Slot, {Geometry.Bounds.X + Slot.Position.X, Geometry.Bounds.Y + Slot.Position.Y, Slot.Size.X, Slot.Size.Y});
}
} // namespace LSG::Slate
