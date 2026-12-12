#pragma once

#include "Widget.h"
#include "SlateStyle.h"

namespace LSG::Slate {
enum class EAlignment { Fill, Start, Center, End };
struct FSlot {
    FWidget Widget{};
    FMargin Padding{};
    EAlignment Horizontal = EAlignment::Fill, Vertical = EAlignment::Fill;
    float Fill = 0;
    int Row = 0, Column = 0;
    FVector2 Position{}, Size{};
};
class SPanel : public SWidget {
public:
    bool AddSlot(FSlot Slot);
    void ClearSlots();
    std::vector<FWidget> GetChildren() const override { return CollectChildren(); }
    const std::vector<FSlot>& GetSlots() const { return Slots; }
protected:
    std::vector<FSlot> Slots;
    std::vector<FWidget> CollectChildren() const;
    void ArrangeSlot(const FSlot& Slot, FRect Bounds);
};
class SBox : public SCompoundWidget {
public:
    void SetPadding(FMargin Value) { CheckThread(); Padding = Value; Invalidate(); }
    void SetSize(FVector2 Value) { CheckThread(); Size = Value; Invalidate(); }
    std::string GetTypeName() const override { return "SBox"; }
protected:
    FMargin Padding;
    FVector2 Size{-1, -1};
    FVector2 ComputeDesiredSize() override { return MeasureBox(); }
    void OnArrange() override { ArrangeBox(); }
    FVector2 MeasureBox();
    void ArrangeBox();
};
class SBorder : public SBox {
public:
    void SetColor(FColor Value) { CheckThread(); Color = Value; Invalidate(); }
    std::string GetTypeName() const override { return "SBorder"; }
protected:
    FColor Color = FSlateStyleSet::Get().Color("panel");
    void OnPaint(FDrawList& Out) const override { AddRect(Out, Geometry.Bounds, Color); }
};
class SLinearBox : public SPanel {
public:
    explicit SLinearBox(bool bInHorizontal) : bHorizontal(bInHorizontal) {}
protected:
    bool bHorizontal;
    FVector2 ComputeDesiredSize() override { return MeasureLinear(); }
    void OnArrange() override { ArrangeLinear(); }
    FVector2 MeasureLinear();
    void ArrangeLinear();
};
class SHorizontalBox : public SLinearBox {
public:
    SHorizontalBox() : SLinearBox(true) {}
    std::string GetTypeName() const override { return "SHorizontalBox"; }
};
class SVerticalBox : public SLinearBox {
public:
    SVerticalBox() : SLinearBox(false) {}
    std::string GetTypeName() const override { return "SVerticalBox"; }
};
class SOverlay : public SPanel {
public:
    std::string GetTypeName() const override { return "SOverlay"; }
protected:
    FVector2 ComputeDesiredSize() override { return MeasureOverlay(); }
    void OnArrange() override { ArrangeOverlay(); }
    FVector2 MeasureOverlay();
    void ArrangeOverlay();
};
class SGridPanel : public SPanel {
public:
    std::string GetTypeName() const override { return "SGridPanel"; }
protected:
    FVector2 ComputeDesiredSize() override { return MeasureGrid(); }
    void OnArrange() override { ArrangeGrid(); }
    FVector2 MeasureGrid();
    void ArrangeGrid();
private:
    std::vector<float> Columns, Rows;
    void MeasureTracks();
};
class SScrollBox : public SCompoundWidget {
public:
    void SetScrollOffset(float Value);
    float GetScrollOffset() const { return Offset; }
    void SetViewportSize(FVector2 Value) { CheckThread(); ViewportSize = Value; Invalidate(); }
    void BringIntoView(FRect Bounds) override { Reveal(Bounds); }
    FReply OnPreviewEvent(const FUIEvent& Event) override { return PreviewScroll(Event); }
    FReply OnEvent(const FUIEvent& Event) override { return HandleScroll(Event); }
    std::string GetTypeName() const override { return "SScrollBox"; }
protected:
    float Offset = 0;
    FVector2 ViewportSize{240, 240};
    FVector2 ComputeDesiredSize() override { return ViewportSize; }
    void OnArrange() override { ArrangeScroll(); }
    void ArrangeScroll();
    FReply PreviewScroll(const FUIEvent& Event);
    FReply HandleScroll(const FUIEvent& Event);
    void Reveal(FRect Bounds);
private:
    bool bDragging = false;
    float LastY = 0;
    float StartY = 0;
    bool bPotentialDrag = false;
};
class SSplitter : public SPanel {
public:
    void SetRatio(float Value);
    float GetRatio() const { return Ratio; }
    FReply OnPreviewEvent(const FUIEvent& Event) override { return PreviewSplitter(Event); }
    FReply OnEvent(const FUIEvent& Event) override { return HandleSplitter(Event); }
    std::string GetTypeName() const override { return "SSplitter"; }
protected:
    FVector2 ComputeDesiredSize() override { return MeasureSplitter(); }
    void OnArrange() override { ArrangeSplitter(); }
    void OnPaint(FDrawList& Out) const override { PaintSplitter(Out); }
    FVector2 MeasureSplitter();
    void ArrangeSplitter();
    void PaintSplitter(FDrawList& Out) const;
    FReply PreviewSplitter(const FUIEvent& Event);
    FReply HandleSplitter(const FUIEvent& Event);
private:
    float Ratio = 0.5f;
    bool bDragging = false;
};
class SWrapBox : public SPanel {
public:
    void SetWrapWidth(float Value) { CheckThread(); WrapWidth = std::max(1.0f, Value); Invalidate(); }
    std::string GetTypeName() const override { return "SWrapBox"; }
protected:
    float WrapWidth = 400;
    float AvailableWidth = 400;
    FVector2 ComputeDesiredSize() override { return MeasureWrap(); }
    void OnArrange() override { ArrangeWrap(); }
    FVector2 MeasureWrap();
    void ArrangeWrap();
};
class SCanvas : public SPanel {
public:
    std::string GetTypeName() const override { return "SCanvas"; }
protected:
    FVector2 ComputeDesiredSize() override { return MeasureCanvas(); }
    void OnArrange() override { ArrangeCanvas(); }
    FVector2 MeasureCanvas();
    void ArrangeCanvas();
};
} // namespace LSG::Slate
