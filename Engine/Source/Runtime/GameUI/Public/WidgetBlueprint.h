#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "Geometry.h"

namespace LSG::GameUI {
using Slate::FMargin;
using Slate::FRect;
using Slate::FVector2;
enum class EWidgetKind {
    Canvas,
    Overlay,
    HorizontalBox,
    VerticalBox,
    Grid,
    ScrollBox,
    Button,
    Text,
    Image,
    ProgressBar,
    Slider,
    CheckBox,
    TextBox,
    ListView
};
enum class EAnimatedProperty { X, Y, Value };

/** Canvas offsets are position/size for fixed anchors, edge margins for stretched axes. */
struct FWidgetLayout {
    FVector2 AnchorMin{}, AnchorMax{}, Alignment{};
    FRect Offsets{24, 24, 240, 56};
    int Row = 0, Column = 0;
};
struct FWidgetNode {
    std::uint32_t Id = 0, Parent = 0;
    EWidgetKind Kind = EWidgetKind::Text;
    std::string Name, Text = "Text", TextKey, TextBinding, ValueBinding, VisibleBinding, Action;
    std::string Image = "LSG.Checker";
    std::vector<std::string> Items;
    FWidgetLayout Layout;
    float Value = 0.75f, FontSize = 28;
    bool bVisible = true, bEnabled = true;
};
struct FWidgetKeyframe {
    float Time = 0, Value = 0;
};
struct FWidgetAnimation {
    std::string Name;
    std::uint32_t Target = 0;
    EAnimatedProperty Property = EAnimatedProperty::Value;
    bool bLoop = false;
    std::vector<FWidgetKeyframe> Keys;
};

/** Portable, bounded UI document. Loading and validation never partially replace a document. */
struct FWidgetBlueprint {
    static constexpr std::size_t MaxNodes = 512, MaxBytes = 2 * 1024 * 1024;
    std::string Name = "WBP_MainMenu";
    std::vector<FWidgetNode> Nodes;
    std::vector<FWidgetAnimation> Animations;
    std::map<std::string, std::map<std::string, std::string>> Translations;
    const FWidgetNode* Find(std::uint32_t Id) const;
    FWidgetNode* Find(std::uint32_t Id);
    bool Validate(std::string& Error) const;
    std::string ToJson() const;
    static bool FromJson(const std::string& Json, FWidgetBlueprint& Out, std::string& Error);
    bool Save(const std::string& Path, std::string& Error) const;
    static bool Load(const std::string& Path, FWidgetBlueprint& Out, std::string& Error);
    static FWidgetBlueprint MainMenu();
    static FWidgetBlueprint HUD();
};
const char* WidgetKindName(EWidgetKind Kind);
bool IsPanel(EWidgetKind Kind);
/** Piecewise-linear, endpoint-clamped animation evaluation. */
float Evaluate(const FWidgetAnimation& Animation, float Time);
/** Short-edge game DPI rule; independent of editor density/scale. */
float GameDPIScale(FVector2 Resolution);
FRect ResolveAnchors(const FWidgetLayout& Layout, FRect Parent);
}  // namespace LSG::GameUI
