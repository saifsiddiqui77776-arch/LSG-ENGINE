#pragma once

#include "Application.h"
#include "VirtualViews.h"

namespace LSG::Slate {
/** Phase 8 acceptance app. Bitmap debug presentation is replaced in Phase 9. */
class FWidgetGallery {
public:
    FWidgetGallery();
    void Frame(FVector2 Size, double DeltaSeconds, FDrawList& Out);
    FSlateApplication& GetApplication() { return Application; }
    std::shared_ptr<STreeView> GetTree() const { return Tree; }
    std::size_t GetClickCount() const { return ClickCount; }
    FRect GetLanguageBounds() const {
        return (Languages->GetVisibility() == EVisibility::Collapsed ? SmallLanguages : Languages)->GetGeometry().Bounds;
    }
    FRect GetDensityButtonBounds() const { return DensityButton->GetGeometry().Bounds; }
    FRect GetScaleButtonBounds() const { return ScaleButton->GetGeometry().Bounds; }
private:
    FSlateApplication Application;
    std::shared_ptr<STreeView> Tree;
    std::shared_ptr<SProgressBar> Progress;
    std::shared_ptr<STextBlock> Status;
    FWidget Languages, SmallLanguages, IconRow, CommandBar, DensityButton, ScaleButton;
    std::size_t ClickCount = 0;
    FCurveSequence Animation;
    FCurveHandle Curve;
};
} // namespace LSG::Slate
