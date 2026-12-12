#pragma once

#include "Geometry.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace LSG::Slate {
struct FShapedGlyph {
    std::uint32_t Glyph = 0, Cluster = 0, Face = 0;
    float X = 0, Y = 0, Advance = 0;
};
struct FShapedText {
    std::vector<FShapedGlyph> Glyphs;
    FVector2 Size;
    bool bMissingGlyphs = false;
};
struct FAtlasGlyph {
    FRect UV;
    float Width = 0, Height = 0, Left = 0, Top = 0;
    std::uint32_t Page = 0;
};
struct FAtlasPage {
    std::vector<std::uint8_t> Pixels;
    std::uint64_t Revision = 0;
};
/** Game-thread FreeType/HarfBuzz/Unicode bidi service. Font memory stays owned here. */
class FSlateText {
public:
    static constexpr unsigned AtlasSize = 1024, RasterSize = 48, Spread = 6, MaxPages = 8;
    explicit FSlateText(unsigned InAtlasSize = AtlasSize, unsigned InMaxPages = MaxPages);
    ~FSlateText();
    FSlateText(const FSlateText&) = delete;
    FSlateText& operator=(const FSlateText&) = delete;
    bool AddFont(std::vector<std::uint8_t> Bytes);
    bool LoadFont(const std::string& Path);
    const FShapedText& Shape(const std::string& Text, float Size = 12);
    FAtlasGlyph GetGlyph(std::uint32_t Face, std::uint32_t Glyph);
    const std::vector<FAtlasPage>& GetPages() const;
    std::size_t GetFontCount() const;
    unsigned GetAtlasSize() const;
    bool IsAtlasFull() const;
    /** Only call after retiring all draw lists that refer to the previous atlas. */
    void ResetAtlas();
    static FSlateText* Get();
    static void Set(FSlateText* Text);
private:
    struct FImpl;
    std::unique_ptr<FImpl> Impl;
};
} // namespace LSG::Slate
