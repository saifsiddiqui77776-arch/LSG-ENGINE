#include "Controls.h"
#include "SlateStyle.h"

#include <charconv>
#include <cstdio>

namespace LSG::Slate {
namespace {
std::size_t Previous(const std::string& S, std::size_t P) {
    if (P == 0) return 0;
    --P;
    while (P > 0 && (static_cast<unsigned char>(S[P]) & 0xc0) == 0x80) --P;
    return P;
}
std::size_t Next(const std::string& S, std::size_t P) {
    if (P >= S.size()) return S.size();
    ++P;
    while (P < S.size() && (static_cast<unsigned char>(S[P]) & 0xc0) == 0x80) ++P;
    return P;
}
std::size_t Boundary(const std::string& S, std::size_t P) {
    P = std::min(P, S.size());
    while (P > 0 && P < S.size() && (static_cast<unsigned char>(S[P]) & 0xc0) == 0x80) --P;
    return P;
}
}
bool STextBlock::RefreshText() {
    const auto New = Text.Get();
    if (New == Current) return false;
    Current = New; return true;
}
void SButton::SetText(TAttribute<std::string> Value) {
    auto Label = std::make_shared<STextBlock>(); Label->SetText(std::move(Value)); SetContent(Label);
}
FVector2 SButton::MeasureButton() {
    const auto D = SCompoundWidget::ComputeDesiredSize();
    return {std::max(64.0f, D.X + 16), std::max(24.0f, D.Y + 6)};
}
void SButton::ArrangeButton() {
    if (Content) { auto B = Geometry.Bounds.Inset(FMargin(10, 4, 10, 4)); Content->Arrange({B, Geometry.Clip, Geometry.Scale}); }
}
void SButton::PaintButton(FDrawList& Out) const {
    const auto& Style = FSlateStyleSet::Get();
    const FColor C = Style.Button(!IsEnabled() ? ESlateState::Disabled : bPressed ? ESlateState::Pressed : IsHovered() ? ESlateState::Hovered : ESlateState::Normal);
    AddRect(Out, Geometry.Bounds, C);
    Out.back().Radius = Style.GetRadius();
    if (IsFocused()) { AddRect(Out, Geometry.Bounds, Style.Color("accent")); Out.back().Radius = Style.GetRadius(); Out.back().BorderWidth = 1; }
}
FReply SButton::HandleButton(const FUIEvent& E) {
    if (E.Type == EEventType::PointerDown) { bPressed = true; Invalidate(); return FReply::Handled().CapturePointer().SetFocus(); }
    if (E.Type == EEventType::PointerCancel) { bPressed = false; Invalidate(); return FReply::Handled().ReleasePointer(); }
    if (E.Type == EEventType::PointerUp && bPressed) {
        bPressed = false; Invalidate();
        auto Callback = Clicked;
        if (FSlateStyleSet::Get().HitBounds(Geometry.Bounds).Contains(E.Position) && Callback) Callback();
        return FReply::Handled().ReleasePointer();
    }
    if (E.Type == EEventType::KeyDown && (E.Key == EKey::Enter || E.Key == EKey::Space)) { auto Callback = Clicked; if (Callback) Callback(); return FReply::Handled(); }
    return {};
}
SCheckBox::SCheckBox() {
    SetOnClicked([this] { bChecked = !bChecked; Invalidate(); if (OnChanged) OnChanged(bChecked); });
}
void SCheckBox::PaintCheckBox(FDrawList& Out) const {
    SButton::OnPaint(Out);
    if (bChecked) AddRect(Out, {Geometry.Bounds.X, Geometry.Bounds.Y, 6, Geometry.Bounds.H}, {0.2f, 0.85f, 0.5f, 1});
}
void SSlider::SetValue(float New) {
    CheckThread(); New = std::clamp(FiniteNonnegative(New), 0.0f, 1.0f);
    if (Value == New) return;
    Value = New; Invalidate(); if (OnChanged) OnChanged(Value);
}
void SSlider::PaintSlider(FDrawList& Out) const {
    auto B = Geometry.Bounds;
    AddRect(Out, {B.X, B.Y + B.H * 0.45f, B.W, 4}, {0.3f, 0.32f, 0.35f, 1});
    AddRect(Out, {B.X + std::max(0.0f, B.W - 12) * Value, B.Y + 3, 12, std::max(0.0f, B.H - 6)}, {0.2f, 0.65f, 0.9f, 1});
}
FReply SSlider::HandleSlider(const FUIEvent& E) {
    if (E.Type == EEventType::PointerDown) { bDragging = true; SetValue((E.Position.X - Geometry.Bounds.X) / std::max(1.0f, Geometry.Bounds.W)); return FReply::Handled().CapturePointer().SetFocus(); }
    if (E.Type == EEventType::PointerMove && bDragging) { SetValue((E.Position.X - Geometry.Bounds.X) / std::max(1.0f, Geometry.Bounds.W)); return FReply::Handled(); }
    if ((E.Type == EEventType::PointerUp || E.Type == EEventType::PointerCancel) && bDragging) { bDragging = false; return FReply::Handled().ReleasePointer(); }
    if (E.Type == EEventType::KeyDown) {
        if (E.Key == EKey::Left || E.Key == EKey::Down) { SetValue(Value - 0.05f); return FReply::Handled(); }
        if (E.Key == EKey::Right || E.Key == EKey::Up) { SetValue(Value + 0.05f); return FReply::Handled(); }
        if (E.Key == EKey::Home || E.Key == EKey::End) { SetValue(E.Key == EKey::Home ? 0 : 1); return FReply::Handled(); }
    }
    return {};
}
void SEditableTextBox::SetText(TAttribute<std::string> New) {
    CheckThread(); Text = std::move(New); const auto Value = Text.Get(); Current = Value.substr(0, Boundary(Value, 65536));
    SelectionStart = SelectionEnd = Current.size(); bComposing = false; Invalidate();
}
bool SEditableTextBox::RefreshEditable() {
    if (!Text.IsBound()) return false;
    auto New = Text.Get(); New.resize(Boundary(New, 65536));
    if (New == Current) return false;
    Current = std::move(New); SelectionStart = SelectionEnd = Current.size(); bComposing = false; return true;
}
void SEditableTextBox::SetSelection(std::size_t Start, std::size_t End) {
    CheckThread(); SelectionStart = Boundary(Current, std::min(Start, End)); SelectionEnd = Boundary(Current, std::max(Start, End)); Invalidate();
}
void SEditableTextBox::ReplaceSelection(const std::string& New) {
    if (Text.IsBound()) return;
    const auto Capacity = 65536 - (Current.size() - (SelectionEnd - SelectionStart));
    auto Insert = New.substr(0, Boundary(New, std::min(Capacity, New.size())));
    Current.replace(SelectionStart, SelectionEnd - SelectionStart, Insert);
    SelectionStart += Insert.size(); SelectionEnd = SelectionStart;
    bComposing = false; Invalidate(); if (OnChanged) OnChanged(Current);
}
void SEditableTextBox::SetComposition(std::string New, std::size_t Start, std::size_t End) {
    CheckThread();
    if (bComposing) SetSelection(CompositionStart, CompositionEnd);
    const auto Begin = SelectionStart;
    ReplaceSelection(New);
    CompositionStart = Begin; CompositionEnd = SelectionEnd; bComposing = true;
    SetSelection(Begin + std::min(Start, New.size()), Begin + std::min(End, New.size()));
}
FReply SEditableTextBox::HandleText(const FUIEvent& E) {
    if (E.Type == EEventType::PointerDown) { SetSelection(Current.size(), Current.size()); return FReply::Handled().SetFocus(); }
    if (E.Type == EEventType::Text) {
        if (E.bTextSnapshot && !Text.IsBound()) {
            Current = E.Text.substr(0, Boundary(E.Text, 65536)); SetSelection(E.SelectionStart, E.SelectionEnd);
            bComposing = E.CompositionStart >= 0 && E.CompositionEnd >= E.CompositionStart;
            CompositionStart = Boundary(Current, bComposing ? static_cast<std::size_t>(E.CompositionStart) : 0);
            CompositionEnd = Boundary(Current, bComposing ? static_cast<std::size_t>(E.CompositionEnd) : 0);
            Invalidate(); if (OnChanged) OnChanged(Current);
        } else { if (bComposing) SetSelection(CompositionStart, CompositionEnd); ReplaceSelection(E.Text); }
        return FReply::Handled();
    }
    if (E.Type != EEventType::KeyDown) return {};
    if (E.Key == EKey::Enter) { bComposing = false; if (OnCommitted) OnCommitted(Current); return FReply::Handled(); }
    if (E.Key == EKey::Backspace) { if (SelectionStart == SelectionEnd) SelectionStart = Previous(Current, SelectionStart); ReplaceSelection(""); return FReply::Handled(); }
    if (E.Key == EKey::Delete) { if (SelectionStart == SelectionEnd) SelectionEnd = Next(Current, SelectionEnd); ReplaceSelection(""); return FReply::Handled(); }
    if (E.Key == EKey::Left) { const auto P = Previous(Current, SelectionStart); SetSelection(P, E.bShift ? SelectionEnd : P); return FReply::Handled(); }
    if (E.Key == EKey::Right) { const auto P = Next(Current, SelectionEnd); SetSelection(E.bShift ? SelectionStart : P, P); return FReply::Handled(); }
    if (E.Key == EKey::Home || E.Key == EKey::End) { const auto P = E.Key == EKey::Home ? 0 : Current.size(); SetSelection(P, P); return FReply::Handled(); }
    return {};
}
void SEditableTextBox::PaintEditable(FDrawList& Out) const {
    AddRect(Out, Geometry.Bounds, FSlateStyleSet::Get().Color("window"));
    Out.back().Radius = FSlateStyleSet::Get().GetRadius();
    AddRect(Out, Geometry.Bounds, FSlateStyleSet::Get().Color(IsFocused() ? "accent" : "border"));
    Out.back().Radius = FSlateStyleSet::Get().GetRadius(); Out.back().BorderWidth = FSlateStyleSet::Get().GetSeparator();
    AddText(Out, Geometry.Bounds.Inset(FMargin(6)), Current);
}
SSpinBox::SSpinBox() {
    SetValue(0);
    OnCommitted = [this](const std::string& S) {
        float Parsed = 0;
        const auto Result = std::from_chars(S.data(), S.data() + S.size(), Parsed);
        if (Result.ec == std::errc{} && Result.ptr == S.data() + S.size() && std::isfinite(Parsed)) SetValue(Parsed);
        else SetValue(Value);
    };
}
void SSpinBox::SetRange(float Min, float Max, float InStep) {
    CheckThread();
    if (!std::isfinite(Min) || !std::isfinite(Max) || Min > Max || !std::isfinite(InStep) || InStep <= 0) return;
    Minimum = Min; Maximum = Max; Step = InStep; SetValue(Value);
}
void SSpinBox::SetValue(float New) {
    CheckThread(); if (!std::isfinite(New)) return;
    const float Old = Value; Value = std::clamp(New, Minimum, Maximum);
    char Buffer[64]; std::snprintf(Buffer, sizeof(Buffer), "%.6g", static_cast<double>(Value));
    SetText(std::string(Buffer)); if (Old != Value && OnValueChanged) OnValueChanged(Value);
}
FReply SSpinBox::HandleSpin(const FUIEvent& E) {
    if (E.Type == EEventType::Wheel) { SetValue(Value + E.WheelDelta * Step); return FReply::Handled(); }
    if (E.Type == EEventType::KeyDown && (E.Key == EKey::Up || E.Key == EKey::Down)) { SetValue(Value + (E.Key == EKey::Up ? Step : -Step)); return FReply::Handled(); }
    return SEditableTextBox::OnEvent(E);
}
FReply SSearchBox::HandleSearch(const FUIEvent& E) {
    if (E.Type == EEventType::KeyDown && E.Key == EKey::Escape) { SetSelection(0, Current.size()); ReplaceSelection(""); return FReply::Handled(); }
    return SEditableTextBox::OnEvent(E);
}
void SMenuAnchor::SetAnchor(FWidget New) {
    CheckThread(); if (Anchor == New || (New && !Adopt(New))) return;
    Orphan(Anchor); Anchor = std::move(New);
    Slots.clear(); if (Anchor) Slots.push_back(FSlot{.Widget = Anchor}); if (Menu) Slots.push_back(FSlot{.Widget = Menu}); Invalidate();
}
void SMenuAnchor::SetMenu(FWidget New) {
    CheckThread(); if (Menu == New || (New && !Adopt(New))) return;
    Orphan(Menu); Menu = std::move(New);
    if (Menu) Menu->SetVisibility(bOpen ? EVisibility::Visible : EVisibility::Collapsed);
    Slots.clear(); if (Anchor) Slots.push_back(FSlot{.Widget = Anchor}); if (Menu) Slots.push_back(FSlot{.Widget = Menu}); Invalidate();
}
void SMenuAnchor::SetOpen(bool bValue) { CheckThread(); bOpen = bValue; if (Menu) Menu->SetVisibility(bOpen ? EVisibility::Visible : EVisibility::Collapsed); Invalidate(); }
FVector2 SMenuAnchor::MeasureAnchor() {
    const auto A = Anchor ? Anchor->GetDesiredSize() : FVector2{};
    return A;
}
void SMenuAnchor::ArrangeAnchor() {
    const float H = Anchor ? Anchor->GetDesiredSize().Y : 0;
    if (Anchor) Anchor->Arrange({{Geometry.Bounds.X, Geometry.Bounds.Y, Geometry.Bounds.W, H}, Geometry.Clip, Geometry.Scale});
}
void SMenuAnchor::ArrangeMenuPopup(FRect Viewport) {
    if (!bOpen || !Menu) return;
    const auto D = Menu->GetDesiredSize();
    const float W = std::min(Viewport.W, std::max(Geometry.Bounds.W, D.X));
    const float H = std::min(Viewport.H, D.Y);
    float Y = Geometry.Bounds.Y + Geometry.Bounds.H;
    if (Y + H > Viewport.Y + Viewport.H) Y = std::max(Viewport.Y, Geometry.Bounds.Y - H);
    const float X = std::clamp(Geometry.Bounds.X, Viewport.X, Viewport.X + Viewport.W - W);
    Menu->Arrange({{X, Y, W, H}, Viewport, Geometry.Scale});
}
void SMenuAnchor::CloseOutside(FVector2 Position) {
    if (bOpen && !Geometry.Bounds.Contains(Position) && (!Menu || !Menu->GetGeometry().Bounds.Contains(Position))) SetOpen(false);
}
FReply SMenuAnchor::HandleMenu(const FUIEvent& E) {
    if (E.Type == EEventType::KeyDown && E.Key == EKey::Escape && bOpen) { SetOpen(false); return FReply::Handled(); }
    return {};
}
void SComboButton::Initialize(std::string Label, FWidget MenuContent) {
    auto Button = std::make_shared<SButton>(); Button->SetText(std::move(Label));
    Button->SetOnClicked([this] { SetOpen(!bOpen); }); SetAnchor(Button); SetMenu(std::move(MenuContent));
}
void SComboBox::SetOptions(std::vector<std::string> Values) {
    CheckThread(); Options = std::move(Values); Selected = 0;
    Button = std::make_shared<SButton>(); Button->SetText(Options.empty() ? std::string("Empty") : Options[0]);
    Button->SetOnClicked([this] { SetOpen(!bOpen); }); SetAnchor(Button);
    auto List = std::make_shared<SVerticalBox>();
    for (std::size_t I = 0; I < Options.size(); ++I) {
        auto Item = std::make_shared<SButton>(); Item->SetText(Options[I]);
        Item->SetOnClicked([this, I] { SetSelectedIndex(I); SetOpen(false); }); List->AddSlot(FSlot{.Widget = Item});
    }
    SetMenu(List); SetOpen(false);
}
void SComboBox::SetSelectedIndex(std::size_t I) {
    CheckThread(); if (I >= Options.size()) return;
    Selected = I; if (Button) Button->SetText(Options[I]); Invalidate(); if (OnSelectionChanged) OnSelectionChanged(I);
}
FReply SComboBox::HandleCombo(const FUIEvent& E) {
    if (E.Type == EEventType::KeyDown && !Options.empty() && (E.Key == EKey::Down || E.Key == EKey::Up)) {
        SetSelectedIndex(E.Key == EKey::Down ? std::min(Selected + 1, Options.size() - 1) : (Selected > 0 ? Selected - 1 : 0)); return FReply::Handled();
    }
    return SMenuAnchor::OnEvent(E);
}
void SColorPicker::Initialize(FColor Initial) {
    CheckThread(); ClearSlots(); Color = Initial; Preview = std::make_shared<SBorder>(); Preview->SetColor(Color); Preview->SetSize({180, 24}); AddSlot(FSlot{.Widget = Preview});
    for (int I = 0; I < 4; ++I) {
        auto Slider = std::make_shared<SSlider>();
        const float Channels[] = {Color.R, Color.G, Color.B, Color.A}; Slider->SetValue(Channels[I]);
        Slider->OnChanged = [this, I](float V) {
            if (I == 0) Color.R = V; else if (I == 1) Color.G = V; else if (I == 2) Color.B = V; else Color.A = V;
            Preview->SetColor(Color); if (OnColorChanged) OnColorChanged(Color);
        };
        AddSlot(FSlot{.Widget = Slider});
    }
}
void SToolTip::SetText(TAttribute<std::string> Value) {
    auto Label = std::make_shared<STextBlock>(); Label->SetText(std::move(Value)); SetPadding(FMargin(8)); SetContent(Label);
}
void SExpandableArea::Initialize(std::string Label, FWidget InBody) {
    CheckThread(); ClearSlots(); Body = std::move(InBody);
    auto Header = std::make_shared<SButton>(); Header->SetText(std::move(Label)); Header->SetOnClicked([this] { SetExpanded(!bExpanded); });
    AddSlot(FSlot{.Widget = Header}); if (Body) AddSlot(FSlot{.Widget = Body}); SetExpanded(bExpanded);
}
void SExpandableArea::SetExpanded(bool bValue) { CheckThread(); bExpanded = bValue; if (Body) Body->SetVisibility(bExpanded ? EVisibility::Visible : EVisibility::Collapsed); Invalidate(); }
void SProgressBar::PaintProgress(FDrawList& Out) const {
    AddRect(Out, Geometry.Bounds, {0.1f, 0.12f, 0.14f, 1});
    auto B = Geometry.Bounds; B.W *= Value; AddRect(Out, B, {0.15f, 0.65f, 0.4f, 1});
}
} // namespace LSG::Slate
