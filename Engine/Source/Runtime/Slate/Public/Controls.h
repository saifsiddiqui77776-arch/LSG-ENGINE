#pragma once

#include "Panels.h"

namespace LSG::Slate {
class STextBlock : public SWidget {
public:
    void SetText(TAttribute<std::string> Value) { CheckThread(); Text = std::move(Value); Current = Text.Get(); Invalidate(); }
    const std::string& GetText() const { return Current; }
    std::string GetTypeName() const override { return "STextBlock"; }
protected:
    TAttribute<std::string> Text;
    std::string Current;
    bool PollAttributes() override;
    FVector2 ComputeDesiredSize() override { return {static_cast<float>(Current.size()) * 8 + 8, 28}; }
    void OnPaint(FDrawList& Out) const override { AddText(Out, Geometry.Bounds, Current); }
};
class SImage : public SWidget {
public:
    void SetImage(std::string Value, FVector2 InSize = {48, 48}) { CheckThread(); Resource = std::move(Value); Size = InSize; Invalidate(); }
    std::string GetTypeName() const override { return "SImage"; }
protected:
    std::string Resource = "LSG";
    FVector2 Size{48, 48};
    FVector2 ComputeDesiredSize() override { return Size; }
    void OnPaint(FDrawList& Out) const override { Out.push_back({EDrawType::Image, Geometry.Bounds, Geometry.Clip, {0.25f, 0.65f, 0.85f, 1}, {}, Resource}); }
};
class SButton : public SCompoundWidget {
public:
    void SetText(TAttribute<std::string> Value);
    void SetOnClicked(std::function<void()> Fn) { CheckThread(); Clicked = std::move(Fn); }
    bool IsFocusable() const override { return true; }
    FReply OnEvent(const FUIEvent& Event) override;
    std::string GetTypeName() const override { return "SButton"; }
protected:
    bool bPressed = false;
    std::function<void()> Clicked;
    FVector2 ComputeDesiredSize() override;
    void OnArrange() override;
    void OnPaint(FDrawList& Out) const override;
};
class SCheckBox : public SButton {
public:
    SCheckBox();
    void SetChecked(bool bValue) { CheckThread(); bChecked = bValue; Invalidate(); }
    bool IsChecked() const { return bChecked; }
    std::function<void(bool)> OnChanged;
    std::string GetTypeName() const override { return "SCheckBox"; }
protected:
    void OnPaint(FDrawList& Out) const override;
private:
    bool bChecked = false;
};
class SSlider : public SWidget {
public:
    void SetValue(float Value);
    float GetValue() const { return Value; }
    bool IsFocusable() const override { return true; }
    FReply OnEvent(const FUIEvent& Event) override;
    std::function<void(float)> OnChanged;
    std::string GetTypeName() const override { return "SSlider"; }
protected:
    float Value = 0;
    bool bDragging = false;
    FVector2 ComputeDesiredSize() override { return {160, 40}; }
    void OnPaint(FDrawList& Out) const override;
};
class SEditableTextBox : public SWidget {
public:
    void SetText(TAttribute<std::string> Value);
    const std::string& GetText() const { return Current; }
    void SetSelection(std::size_t Start, std::size_t End);
    void SetComposition(std::string Text, std::size_t Start, std::size_t End);
    bool IsFocusable() const override { return true; }
    FReply OnEvent(const FUIEvent& Event) override;
    std::function<void(const std::string&)> OnChanged, OnCommitted;
    std::string GetTypeName() const override { return "SEditableTextBox"; }
protected:
    TAttribute<std::string> Text;
    std::string Current;
    std::size_t SelectionStart = 0, SelectionEnd = 0;
    std::size_t CompositionStart = 0, CompositionEnd = 0;
    bool bComposing = false;
    bool PollAttributes() override;
    FVector2 ComputeDesiredSize() override { return {200, 40}; }
    void OnPaint(FDrawList& Out) const override;
    void ReplaceSelection(const std::string& Value);
};
class SSpinBox : public SEditableTextBox {
public:
    SSpinBox();
    void SetRange(float InMin, float InMax, float InStep = 1);
    void SetValue(float InValue);
    float GetValue() const { return Value; }
    FReply OnEvent(const FUIEvent& Event) override;
    std::function<void(float)> OnValueChanged;
    std::string GetTypeName() const override { return "SSpinBox"; }
private:
    float Value = 0, Minimum = 0, Maximum = 100, Step = 1;
};
class SSearchBox : public SEditableTextBox {
public:
    FReply OnEvent(const FUIEvent& Event) override;
    std::string GetTypeName() const override { return "SSearchBox"; }
};
class SMenuAnchor : public SPanel {
public:
    SMenuAnchor() = default;
    void SetAnchor(FWidget Value);
    void SetMenu(FWidget Value);
    void SetOpen(bool bValue);
    bool IsOpen() const { return bOpen; }
    FReply OnEvent(const FUIEvent& Event) override;
    std::string GetTypeName() const override { return "SMenuAnchor"; }
protected:
    FWidget Anchor, Menu;
    bool bOpen = false;
    FVector2 ComputeDesiredSize() override;
    void OnArrange() override;
};
class SComboButton : public SMenuAnchor {
public:
    void Initialize(std::string Label, FWidget MenuContent);
    std::string GetTypeName() const override { return "SComboButton"; }
};
class SComboBox : public SMenuAnchor {
public:
    void SetOptions(std::vector<std::string> Values);
    void SetSelectedIndex(std::size_t Index);
    std::size_t GetSelectedIndex() const { return Selected; }
    FReply OnEvent(const FUIEvent& Event) override;
    std::function<void(std::size_t)> OnSelectionChanged;
    std::string GetTypeName() const override { return "SComboBox"; }
private:
    std::vector<std::string> Options;
    std::shared_ptr<SButton> Button;
    std::size_t Selected = 0;
};
class SColorPicker : public SVerticalBox {
public:
    void Initialize(FColor Initial = {1, 0.5f, 0.25f, 1});
    FColor GetColor() const { return Color; }
    std::function<void(FColor)> OnColorChanged;
    std::string GetTypeName() const override { return "SColorPicker"; }
private:
    FColor Color;
    std::shared_ptr<SBorder> Preview;
};
class SToolTip : public SBorder {
public:
    void SetText(TAttribute<std::string> Value);
    void Show(bool bValue) { SetVisibility(bValue ? EVisibility::HitTestInvisible : EVisibility::Collapsed); }
    std::string GetTypeName() const override { return "SToolTip"; }
};
class SExpandableArea : public SVerticalBox {
public:
    void Initialize(std::string Label, FWidget Body);
    void SetExpanded(bool bValue);
    bool IsExpanded() const { return bExpanded; }
    std::string GetTypeName() const override { return "SExpandableArea"; }
private:
    FWidget Body;
    bool bExpanded = true;
};
class SProgressBar : public SWidget {
public:
    void SetValue(float InValue) { CheckThread(); Value = std::clamp(FiniteNonnegative(InValue), 0.0f, 1.0f); Invalidate(); }
    float GetValue() const { return Value; }
    std::string GetTypeName() const override { return "SProgressBar"; }
protected:
    float Value = 0;
    FVector2 ComputeDesiredSize() override { return {160, 24}; }
    void OnPaint(FDrawList& Out) const override;
};
} // namespace LSG::Slate
