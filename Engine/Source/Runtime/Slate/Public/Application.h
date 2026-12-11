#pragma once

#include "Commands.h"

namespace LSG::Slate {
class FSlateApplication {
public:
    void SetRoot(FWidget Value);
    FWidget GetRoot() const { return Root; }
    void Frame(FVector2 Size, double DeltaSeconds, FDrawList& Out);
    bool RouteEvent(FUIEvent Event);
    void SetFocus(FWidget Widget);
    FWidget GetFocus() const { return Focus.lock(); }
    FWidget GetCapture() const { return Capture.lock(); }
    void CancelInput();
    void BeginDrag(std::shared_ptr<FDragDropOperation> Operation);
    void SetCommands(std::shared_ptr<FUICommandList> Value) { Commands = std::move(Value); }
    std::vector<FWidget> HitTest(FVector2 Position) const;
private:
    FWidget Root;
    std::weak_ptr<SWidget> Focus, Capture, DragTarget;
    std::vector<std::weak_ptr<SWidget>> HoverPath;
    unsigned StyleRevision = 0;
    std::shared_ptr<FDragDropOperation> Drag;
    std::shared_ptr<FUICommandList> Commands;
    bool IsAttached(const FWidget& Widget) const;
    bool IsInteractive(const FWidget& Widget) const;
    std::vector<FWidget> PathTo(FWidget Widget) const;
    bool Dispatch(const std::vector<FWidget>& Path, const FUIEvent& Event);
    void ApplyReply(const FWidget& Widget, const FReply& Reply);
    bool Navigate(bool bReverse);
};
} // namespace LSG::Slate
