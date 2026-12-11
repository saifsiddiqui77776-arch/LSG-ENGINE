#include "SlateStyle.h"
#include "SlateThemeData.h"
#include <nlohmann/json.hpp>
#include <charconv>

namespace LSG::Slate {
FSlateStyleSet::FSlateStyleSet() { LoadJson(kSlateTheme); }
FSlateStyleSet& FSlateStyleSet::Get() { static thread_local FSlateStyleSet Style; return Style; }
bool FSlateStyleSet::LoadJson(const std::string& Text) {
    if (Text.size() > 65536) return false;
    const auto Json = nlohmann::json::parse(Text, nullptr, false);
    if (!Json.is_object()) return false;
    auto New = Colors;
    for (const auto* Name : {"window", "panel", "header", "widget", "text", "dimText", "accent", "warning", "axisX", "axisY", "axisZ", "hover", "pressed", "disabled", "border"}) {
        if (!Json.contains(Name) || !Json[Name].is_string()) return false;
        const auto Hex = Json[Name].get<std::string>();
        if (Hex.size() != 7 || Hex[0] != '#') return false;
        unsigned RGB = 0;
        const auto Parsed = std::from_chars(Hex.data() + 1, Hex.data() + 7, RGB, 16);
        if (Parsed.ec != std::errc{} || Parsed.ptr != Hex.data() + 7) return false;
        New[Name] = {((RGB >> 16) & 255) / 255.0f, ((RGB >> 8) & 255) / 255.0f, (RGB & 255) / 255.0f, 1};
    }
    for (const auto* Name : {"fontSize", "radius", "separator"}) if (!Json.contains(Name) || !Json[Name].is_number()) return false;
    const float Font = Json["fontSize"].get<float>(), R = Json["radius"].get<float>(), S = Json["separator"].get<float>();
    if (!std::isfinite(Font) || Font < 8 || Font > 32 || !std::isfinite(R) || R < 0 || R > 16 || !std::isfinite(S) || S < 0 || S > 4) return false;
    Colors = std::move(New); FontSize = Font; Radius = R; Separator = S; ++Revision; return true;
}
FColor FSlateStyleSet::Color(const std::string& Name) const { const auto It = Colors.find(Name); return It == Colors.end() ? FColor{} : It->second; }
FColor FSlateStyleSet::Button(ESlateState State) const {
    return Color(State == ESlateState::Hovered ? "hover" : State == ESlateState::Pressed ? "pressed" : State == ESlateState::Disabled ? "disabled" : "widget");
}
FRect FSlateStyleSet::HitBounds(FRect B) const {
    if (Density == ESlateDensity::Touch) { const float W = std::max(B.W, 40.0f), H = std::max(B.H, 40.0f); B.X -= (W - B.W) / 2; B.Y -= (H - B.H) / 2; B.W = W; B.H = H; }
    return B;
}
} // namespace LSG::Slate
