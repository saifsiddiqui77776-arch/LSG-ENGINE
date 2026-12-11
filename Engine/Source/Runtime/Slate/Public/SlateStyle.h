#pragma once

#include "Geometry.h"
#include <map>
#include <string>

namespace LSG::Slate {
enum class ESlateDensity { Compact, Touch };
enum class ESlateState { Normal, Hovered, Pressed, Disabled };
/** Theme tokens are display-space colors; UI targets use UNORM to preserve these values. */
class FSlateStyleSet {
public:
    FSlateStyleSet();
    bool LoadJson(const std::string& Json);
    FColor Color(const std::string& Name) const;
    FColor Button(ESlateState State) const;
    float GetFontSize() const { return FontSize; }
    float GetRadius() const { return Radius; }
    float GetSeparator() const { return Separator; }
    float GetScale() const { return Scale; }
    void SetScale(float Value) { Scale = std::clamp(std::isfinite(Value) ? Value : 1.0f, 1.0f, 2.0f); ++Revision; }
    ESlateDensity GetDensity() const { return Density; }
    void SetDensity(ESlateDensity Value) { Density = Value; ++Revision; }
    unsigned GetRevision() const { return Revision; }
    FRect HitBounds(FRect Visual) const;
    static FSlateStyleSet& Get();
private:
    std::map<std::string, FColor> Colors;
    float FontSize = 12, Radius = 3, Separator = 1, Scale = 1;
    ESlateDensity Density = ESlateDensity::Touch;
    unsigned Revision = 0;
};
} // namespace LSG::Slate
