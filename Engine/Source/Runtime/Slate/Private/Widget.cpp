#include "Widget.h"
#include "SlateStyle.h"

namespace LSG::Slate {
void SWidget::Invalidate() {
    CheckThread();
    bPaintDirty = true;
    if (bLayoutDirty) return;
    bLayoutDirty = true;
    if (auto P = Parent.lock()) P->Invalidate();
}
bool SWidget::Adopt(const FWidget& Child) {
    CheckThread();
    if (!Child || Child.get() == this || Child->GetParent()) return false;
    for (auto P = GetParent(); P; P = P->GetParent()) if (P == Child) return false;
    Child->CheckThread();
    Child->Parent = shared_from_this();
    Invalidate();
    return true;
}
void SWidget::Orphan(const FWidget& Child) {
    CheckThread();
    if (Child && Child->Parent.lock().get() == this) Child->Parent.reset();
    Invalidate();
}
bool SWidget::IsEnabled() const {
    auto P = Parent.lock();
    return bEnabled && (!P || P->IsEnabled());
}
void SWidget::SetVisibility(EVisibility Value) {
    CheckThread();
    if (Visibility != Value) { Visibility = Value; Invalidate(); }
}
void SWidget::Prepass() {
    CheckThread();
    if (PollAttributes()) Invalidate();
    for (auto& Child : GetChildren()) Child->Prepass();
    if (!bLayoutDirty) return;
    DesiredSize = Visibility == EVisibility::Collapsed ? FVector2{} : ComputeDesiredSize();
    DesiredSize.X = FiniteNonnegative(DesiredSize.X);
    DesiredSize.Y = FiniteNonnegative(DesiredSize.Y);
    bLayoutDirty = false;
    ++MeasureCount;
}
void SWidget::Arrange(FGeometry Value) {
    CheckThread();
    Value.Scale = std::isfinite(Value.Scale) && Value.Scale > 0 ? Value.Scale : 1;
    Value.Bounds.W = FiniteNonnegative(Value.Bounds.W);
    Value.Bounds.H = FiniteNonnegative(Value.Bounds.H);
    Value.Clip = Value.Clip.Intersect(Value.Bounds);
    if (!(Geometry.Bounds == Value.Bounds) || !(Geometry.Clip == Value.Clip) || Geometry.Scale != Value.Scale) bPaintDirty = true;
    Geometry = Value;
    OnArrange();
}
void SWidget::Paint(FDrawList& Out) {
    CheckThread();
    if (Visibility == EVisibility::Hidden || Visibility == EVisibility::Collapsed || Geometry.Clip.W <= 0 || Geometry.Clip.H <= 0) return;
    if (bPaintDirty) { CachedPaint.clear(); OnPaint(CachedPaint); bPaintDirty = false; ++PaintCount; }
    Out.insert(Out.end(), CachedPaint.begin(), CachedPaint.end());
    const auto Popup = GetPopup();
    for (auto& Child : GetChildren()) if (Child != Popup) Child->Paint(Out);
}
void SWidget::AddRect(FDrawList& Out, FRect Bounds, FColor Color) const {
    Out.push_back({EDrawType::Rect, Bounds, Geometry.Clip, Color, {}, {}});
}
void SWidget::AddText(FDrawList& Out, FRect Bounds, const std::string& Text, FColor Color) const {
    (void)Color;
    Color = FSlateStyleSet::Get().Color(IsEnabled() ? "text" : "dimText");
    Out.push_back({EDrawType::Text, Bounds, Geometry.Clip, Color, Text, {}});
    Out.back().FontSize = FSlateStyleSet::Get().GetFontSize();
}
void SCompoundWidget::SetContent(FWidget Value) {
    CheckThread();
    if (Value == Content) return;
    if (Value && !Adopt(Value)) return;
    Orphan(Content);
    Content = std::move(Value);
    Invalidate();
}
void SCompoundWidget::ArrangeContent() {
    if (Content) Content->Arrange(Geometry);
}
} // namespace LSG::Slate
