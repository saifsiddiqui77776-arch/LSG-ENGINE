#pragma once

#include <variant>

#include "Application.h"
#include "VirtualViews.h"
#include "WidgetBlueprint.h"

namespace LSG::GameUI {
using FUIValue = std::variant<std::string, float, bool>;
struct FGameUIData {
    std::map<std::string, FUIValue> Fields;
    std::function<void(const std::string&)> OnAction;
};
/** Game-thread player. Owns its UI tree, input/focus, local data and animation clock. */
class FGameUI {
   public:
    FGameUI();
    ~FGameUI() = default;
    FGameUI(const FGameUI&) = delete;
    FGameUI& operator=(const FGameUI&) = delete;
    bool SetBlueprint(const FWidgetBlueprint& Value, std::string& Error);
    void Frame(FVector2 Resolution, FMargin SafeInsets, double Delta, Slate::FDrawList& Out);
    /** Input coordinates are physical game pixels; frame output is in DPI-scaled logical units. */
    bool RouteEvent(Slate::FUIEvent Event);
    Slate::FSlateApplication& GetApplication() { return Application; }
    std::shared_ptr<FGameUIData> GetData() const { return Data; }
    Slate::FWidget GetWidget(std::uint32_t Id) const;
    std::uint32_t Pick(FVector2 LogicalPosition) const;
    FVector2 GetLogicalSize() const { return LogicalSize; }
    float GetDPIScale() const { return DPIScale; }
    void SetLocale(std::string Value) { Locale = std::move(Value); }
    const std::string& GetLocale() const { return Locale; }
    bool PlayAnimation(const std::string& Name);
    void SeekAnimation(float Seconds);
    void PauseAnimation() { bPlaying = false; }
    void StopAnimation() {
        ActiveAnimation.clear();
        Time = 0;
        bPlaying = false;
    }
    float GetAnimationTime() const { return Time; }

   private:
    struct FEntry {
        Slate::FWidget Widget;
        std::shared_ptr<Slate::SBox> Box;
        std::shared_ptr<Slate::STextBlock> Label;
    };
    FWidgetBlueprint Blueprint;
    std::shared_ptr<FGameUIData> Data;
    std::map<std::uint32_t, FEntry> Entries;
    std::shared_ptr<Slate::SBox> SafeRoot;
    Slate::FSlateApplication Application;
    FVector2 LogicalSize{};
    float DPIScale = 1, Time = 0;
    bool bPlaying = false;
    std::string Locale = "en", ActiveAnimation;
};
}  // namespace LSG::GameUI
