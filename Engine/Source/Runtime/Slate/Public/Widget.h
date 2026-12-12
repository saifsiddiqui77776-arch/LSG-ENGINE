#pragma once

#include "Assert.h"
#include "Attribute.h"
#include "Geometry.h"

#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <type_traits>
#include <vector>

namespace LSG::Slate {
class SWidget;
using FWidget = std::shared_ptr<SWidget>;
enum class EVisibility { Visible, Hidden, Collapsed, HitTestInvisible };
enum class EEventType { PointerDown, PointerMove, PointerUp, PointerCancel, Wheel, KeyDown, KeyUp, Text, DragEnter, DragOver, DragLeave, Drop };
enum class EKey { None, Tab, Enter, Space, Escape, Left, Right, Up, Down, Home, End, Backspace, Delete,
                  A, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z, F1, F2, F5, F9 };
struct FDragDropOperation {
    std::string Type;
    std::string Payload;
};
struct FUIEvent {
    EEventType Type = EEventType::PointerMove;
    FVector2 Position;
    EKey Key = EKey::None;
    float WheelDelta = 0;
    bool bShift = false, bControl = false, bAlt = false;
    bool bSecondary = false;
    std::string Text;
    std::shared_ptr<FDragDropOperation> Drag;
    bool bTextSnapshot = false;
    std::size_t SelectionStart = 0, SelectionEnd = 0;
    int CompositionStart = -1, CompositionEnd = -1;
};
struct FReply {
    bool bHandled = false, bCapture = false, bRelease = false, bFocus = false;
    static FReply Handled() { return {true, false, false, false}; }
    static FReply Unhandled() { return {}; }
    FReply& CapturePointer() { bCapture = true; return *this; }
    FReply& ReleasePointer() { bRelease = true; return *this; }
    FReply& SetFocus() { bFocus = true; return *this; }
};
enum class EDrawType { Rect, Text, Image, Spline, NineSlice, Shadow };
struct FDrawElement {
    EDrawType Type = EDrawType::Rect;
    FRect Bounds, Clip;
    FColor Color;
    std::string Text;
    std::string Resource;
    FColor EndColor{0, 0, 0, 0};
    float Radius = 0, BorderWidth = 0, Rotation = 0, FontSize = 12;
    FVector2 Control1{}, Control2{}, End{};
    FMargin Slice{};
    FRect UV{0, 0, 1, 1};
    FRect RoundedClip{};
    float ClipRadius = 0;
};
using FDrawList = std::vector<FDrawElement>;

/** Retained game-thread widget. Parent links are weak; children own their subtree. */
class SWidget : public std::enable_shared_from_this<SWidget> {
public:
    SWidget() : OwnerThread(std::this_thread::get_id()) {}
    virtual ~SWidget() = default;
    SWidget(const SWidget&) = delete;
    SWidget& operator=(const SWidget&) = delete;
    void CheckThread() const { check(OwnerThread == std::this_thread::get_id()); }
    void Invalidate();
    void Prepass();
    void Arrange(FGeometry InGeometry);
    void Paint(FDrawList& Out);
    virtual void Tick(double) { CheckThread(); }
    virtual FReply OnPreviewEvent(const FUIEvent&) { return {}; }
    virtual FReply OnEvent(const FUIEvent&) { return {}; }
    virtual void OnFocusChanged(bool bInFocused) { bFocused = bInFocused; Invalidate(); }
    virtual void OnHoverChanged(bool bInHovered) { bHovered = bInHovered; Invalidate(); }
    virtual bool IsFocusable() const { return false; }
    virtual std::vector<FWidget> GetChildren() const { return {}; }
    virtual FWidget GetPopup() const { return {}; }
    virtual FWidget GetModalRoot() const { return {}; }
    virtual void ArrangePopup(FRect) {}
    virtual void OnOutsidePointerDown(FVector2) {}
    virtual bool SupportsTextInput() const { return false; }
    virtual std::string GetEditableText() const { return {}; }
    virtual void BringIntoView(FRect) {}
    virtual std::string GetTypeName() const { return "SWidget"; }
    const FGeometry& GetGeometry() const { return Geometry; }
    FVector2 GetDesiredSize() const { return DesiredSize; }
    std::shared_ptr<SWidget> GetParent() const { return Parent.lock(); }
    bool IsEnabled() const;
    bool IsFocused() const { return bFocused; }
    bool IsHovered() const { return bHovered; }
    EVisibility GetVisibility() const { return Visibility; }
    void SetVisibility(EVisibility InVisibility);
    void SetEnabled(bool bValue) { CheckThread(); bEnabled = bValue; Invalidate(); }
    bool Adopt(const FWidget& Child);
    void Orphan(const FWidget& Child);
    std::function<FReply(const FUIEvent&)> EventHandler;
    std::size_t GetMeasureCount() const { return MeasureCount; }
    std::size_t GetPaintCount() const { return PaintCount; }
protected:
    virtual FVector2 ComputeDesiredSize() { return {}; }
    virtual void OnArrange() {}
    virtual void OnPaint(FDrawList&) const {}
    virtual bool PollAttributes() { return false; }
    void AddRect(FDrawList& Out, FRect Bounds, FColor Color) const;
    void AddText(FDrawList& Out, FRect Bounds, const std::string& Text, FColor Color = {0.9f, 0.92f, 0.95f, 1}) const;
    FGeometry Geometry;
private:
    std::thread::id OwnerThread;
    std::weak_ptr<SWidget> Parent;
    EVisibility Visibility = EVisibility::Visible;
    FVector2 DesiredSize;
    bool bEnabled = true, bFocused = false, bHovered = false, bLayoutDirty = true, bPaintDirty = true;
    std::size_t MeasureCount = 0, PaintCount = 0;
    FDrawList CachedPaint;
};

class SCompoundWidget : public SWidget {
public:
    void SetContent(FWidget InContent);
    FWidget GetContent() const { return Content; }
    std::vector<FWidget> GetChildren() const override { return Content ? std::vector<FWidget>{Content} : std::vector<FWidget>{}; }
    std::string GetTypeName() const override { return "SCompoundWidget"; }
protected:
    FWidget Content;
    FVector2 ComputeDesiredSize() override { return Content ? Content->GetDesiredSize() : FVector2{}; }
    void OnArrange() override { ArrangeContent(); }
    void ArrangeContent();
};

template <class T> class TWidgetBuilder {
public:
    TWidgetBuilder() : Widget(std::make_shared<T>()) {}
    TWidgetBuilder& Text(TAttribute<std::string> Value) { Widget->SetText(std::move(Value)); return *this; }
    TWidgetBuilder& OnClicked(std::function<void()> Fn) { Widget->SetOnClicked(std::move(Fn)); return *this; }
    TWidgetBuilder& Content(FWidget Child) { Widget->SetContent(std::move(Child)); return *this; }
    TWidgetBuilder& Padding(FMargin Value) { Widget->SetPadding(Value); return *this; }
    TWidgetBuilder& Value(float Value) { Widget->SetValue(Value); return *this; }
    std::shared_ptr<T> Build() const { return Widget; }
    operator std::shared_ptr<T>() const { return Widget; }
    operator FWidget() const requires (!std::is_same_v<T, SWidget>) { return Widget; }
private:
    std::shared_ptr<T> Widget;
};
} // namespace LSG::Slate

#define SNew(Type) ::LSG::Slate::TWidgetBuilder<Type>()
