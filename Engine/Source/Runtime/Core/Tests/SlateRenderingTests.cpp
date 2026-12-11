#include <gtest/gtest.h>
#include "SlateRenderer.h"
#include "SlateStyle.h"
#include "SlateIcons.h"
#include "Gallery.h"
#include <fstream>
#include <set>

using namespace LSG::Slate;
namespace {
void Fonts(FSlateText& Text) {
    for (const auto* Name : {"Inter", "NotoSansSC", "NotoSansArabic", "NotoSansDevanagari"})
        ASSERT_TRUE(Text.LoadFont(std::string(LSG_SLATE_CONTENT) + "/Fonts/" + Name + ".ttf")) << Name;
}
}
TEST(SlateText, LatinKerningAndIndicConjunctUseShapedMetrics) {
    FSlateText Text; Fonts(Text);
    const float Separate = Text.Shape("A").Size.X + Text.Shape("V").Size.X;
    EXPECT_LT(Text.Shape("AV").Size.X, Separate);
    // The pinned Noto Devanagari akhn table maps ka + virama + ssa to glyph 90.
    const auto Ligature = Text.Shape("क्ष");
    ASSERT_EQ(Ligature.Glyphs.size(), 1u); EXPECT_FALSE(Ligature.bMissingGlyphs);
    EXPECT_EQ(Ligature.Glyphs[0].Glyph, 90u); EXPECT_GT(Ligature.Size.X, 0);
}
TEST(SlateText, ChineseArabicAndIndicFallbackHaveNoMissingGlyphs) {
    FSlateText Text; Fonts(Text);
    for (const auto& Sample : {std::string("中文场景编辑器"), std::string("مرحباً بالعالم"), std::string("हिन्दी नमस्ते दुनिया")}) {
        const auto Shape = Text.Shape(Sample);
        ASSERT_FALSE(Shape.Glyphs.empty()); EXPECT_FALSE(Shape.bMissingGlyphs) << Sample;
        EXPECT_GT(Shape.Size.X, 0);
        for (const auto& G : Shape.Glyphs) { EXPECT_NE(G.Glyph, 0u); EXPECT_GT(G.Face, 0u); }
    }
}
TEST(SlateText, UnicodeBidiKeepsLatinDigitsAndReversesArabicClusters) {
    FSlateText Text; Fonts(Text);
    const auto Pure = Text.Shape("مرحبا");
    ASSERT_GT(Pure.Glyphs.size(), 2u); EXPECT_GT(Pure.Glyphs.front().Cluster, Pure.Glyphs.back().Cluster);
    const std::string Input = "LSG مرحبا 123";
    const auto Mixed = Text.Shape(Input); EXPECT_FALSE(Mixed.bMissingGlyphs);
    std::vector<unsigned> Digits;
    for (const auto& G : Mixed.Glyphs) if (G.Cluster >= Input.find("123")) Digits.push_back(G.Cluster);
    ASSERT_EQ(Digits.size(), 3u); EXPECT_LT(Digits[0], Digits[1]); EXPECT_LT(Digits[1], Digits[2]);
}
TEST(SlateText, AtlasCachesSdfGlyphsAndResetRetiresPages) {
    FSlateText Text; Fonts(Text);
    const auto Shape = Text.Shape("A"); ASSERT_EQ(Shape.Glyphs.size(), 1u);
    const auto G = Shape.Glyphs[0]; const auto A = Text.GetGlyph(G.Face, G.Glyph);
    ASSERT_GT(A.Width, 0); ASSERT_EQ(Text.GetPages().size(), 1u);
    const auto Revision = Text.GetPages()[0].Revision;
    EXPECT_EQ(A.UV, Text.GetGlyph(G.Face, G.Glyph).UV); EXPECT_EQ(Revision, Text.GetPages()[0].Revision);
    unsigned Low = 0, High = 0;
    for (std::size_t I = 0; I < Text.GetPages()[0].Pixels.size(); I += 4) { const auto V = Text.GetPages()[0].Pixels[I]; Low += V > 0 && V < 128; High += V > 128; }
    EXPECT_GT(Low, 0u); EXPECT_GT(High, 0u); Text.ResetAtlas(); EXPECT_TRUE(Text.GetPages().empty());
}
TEST(SlateText, InterCrossbarIntersectionAndNormalWeightChineseHaveSolidCoverage) {
    FSlateText Text; Fonts(Text);
    const auto Latin = Text.Shape("t", 48).Glyphs.front();
    const auto T = Text.GetGlyph(Latin.Face, Latin.Glyph);
    const auto Sample = [&](const FAtlasGlyph& G, unsigned X, unsigned Y) {
        const auto Size = Text.GetAtlasSize();
        const auto Left = static_cast<unsigned>(G.UV.X * Size), Top = static_cast<unsigned>(G.UV.Y * Size);
        return Text.GetPages()[G.Page].Pixels[((Top + Y) * Size + Left + X) * 4];
    };
    // Pinned Inter at 48 px: stem/crossbar intersection is (7, -25) from baseline.
    const int X = 7 - static_cast<int>(T.Left), Y = static_cast<int>(T.Top) - 25;
    ASSERT_GE(X, 0); ASSERT_GE(Y, 0); ASSERT_LT(X, T.Width); ASSERT_LT(Y, T.Height);
    EXPECT_GT(Sample(T, X, Y), 128); // Overlapping contours must not cut a hole.
    const auto Chinese = Text.Shape("中", 48).Glyphs.front();
    const auto C = Text.GetGlyph(Chinese.Face, Chinese.Glyph);
    unsigned Solid = 0;
    for (unsigned Row = 0; Row < C.Height; ++Row) for (unsigned Col = 0; Col < C.Width; ++Col)
        Solid += Sample(C, Col, Row) > 128;
    EXPECT_GT(Solid, 350u); // Normal 400 has ~570 pixels; the font's default 100 has ~176.
}
TEST(SlateText, InvalidFontsMalformedUtf8AndInputBoundsAreHandled) {
    FSlateText Text; EXPECT_FALSE(Text.AddFont({1, 2, 3})); Fonts(Text);
    EXPECT_FALSE(Text.Shape(std::string("a\xffz", 3)).Glyphs.empty());
    EXPECT_LE(Text.Shape(std::string(70000, 'a')).Glyphs.size(), 65536u);
    EXPECT_GT(Text.Shape("a", -100).Size.X, 0);
}
TEST(SlateText, FullAtlasStaysBoundedAndRetiresBeforeBuildingTheNextFrame) {
    FSlateText Text(64, 2); Fonts(Text);
    const auto Shape = Text.Shape("WMQXYZABCDEF");
    for (const auto& G : Shape.Glyphs) Text.GetGlyph(G.Face, G.Glyph);
    ASSERT_EQ(Text.GetPages().size(), 2u); ASSERT_TRUE(Text.IsAtlasFull());
    const auto Revision = Text.GetPages().back().Revision;
    FDrawElement Label; Label.Type = EDrawType::Text; Label.Text = "A"; Label.Bounds = {0, 0, 100, 30}; Label.Clip = {0, 0, 100, 30};
    FSlateBatcher Batcher; const auto Data = Batcher.Build({Label}, Text);
    ASSERT_EQ(Data.Instances.size(), 1u); EXPECT_FALSE(Text.IsAtlasFull());
    ASSERT_EQ(Text.GetPages().size(), 1u); EXPECT_GT(Text.GetPages()[0].Revision, Revision);
}
TEST(SlateStyle, ThemeColorsScaleAndTransactionalValidation) {
    FSlateStyleSet Style;
    EXPECT_FLOAT_EQ(Style.Color("window").R, 26.0f / 255);
    EXPECT_FLOAT_EQ(Style.Color("accent").B, 224.0f / 255);
    EXPECT_FALSE(Style.LoadJson("{}")); EXPECT_FLOAT_EQ(Style.Color("panel").R, 36.0f / 255);
    Style.SetScale(9); EXPECT_EQ(Style.GetScale(), 2); Style.SetScale(0); EXPECT_EQ(Style.GetScale(), 1);
    Style.SetDensity(ESlateDensity::Touch); EXPECT_EQ(Style.HitBounds({10, 10, 20, 20}), (FRect{0, 0, 40, 40}));
    Style.SetDensity(ESlateDensity::Compact); EXPECT_EQ(Style.HitBounds({10, 10, 20, 20}), (FRect{10, 10, 20, 20}));
}
TEST(SlateBatcher, PreservesPainterOrderAndMergesAdjacentCompatibleInstances) {
    FSlateText Text; FSlateBatcher Batcher;
    FDrawElement A; A.Bounds = {1, 2, 10, 20}; A.Clip = {0, 0, 100, 100};
    auto Image = A; Image.Type = EDrawType::Image; Image.Resource = "Save";
    const auto Data = Batcher.Build({A, A, Image, A}, Text, 2, {5, 7});
    ASSERT_EQ(Data.Instances.size(), 4u); ASSERT_EQ(Data.Batches.size(), 3u);
    EXPECT_EQ(Data.Batches[0].Count, 2u); EXPECT_EQ(Data.Batches[1].First, 2u);
    EXPECT_EQ(Data.Instances[0].Bounds, (std::array<float, 4>{7, 11, 20, 40}));
}
TEST(SlateBatcher, NineSliceSplineRotationAndRoundedMaskHaveExplicitGeometry) {
    FSlateText Text; FSlateBatcher Batcher;
    FDrawElement Nine; Nine.Type = EDrawType::NineSlice; Nine.Bounds = {0, 0, 120, 60}; Nine.Clip = {0, 0, 200, 200}; Nine.Slice = FMargin(8);
    auto Data = Batcher.Build({Nine}, Text); ASSERT_EQ(Data.Instances.size(), 9u); EXPECT_EQ(Data.Instances[0].Bounds[2], 8);
    FDrawElement Wire = Nine; Wire.Type = EDrawType::Spline; Wire.Control1 = {80, 0}; Wire.Control2 = {20, 100}; Wire.End = {100, 100}; Wire.BorderWidth = 2;
    Data = Batcher.Build({Wire}, Text); EXPECT_EQ(Data.Instances.size(), 64u);
    Nine.Type = EDrawType::Rect; Nine.Rotation = .5f; Nine.RoundedClip = {0, 0, 50, 50}; Nine.ClipRadius = 8;
    Data = Batcher.Build({Nine}, Text); EXPECT_FLOAT_EQ(Data.Instances[0].Transform[1], std::sin(.5f)); EXPECT_EQ(Data.Instances[0].Params[3], 8);
}
TEST(SlateBatcher, ShadowsExtendBeyondShapeAndRotatedTextUsesElementPivot) {
    FSlateText Text; Fonts(Text); FSlateBatcher Batcher;
    FDrawElement Shadow; Shadow.Type = EDrawType::Shadow; Shadow.Bounds = {20, 20, 50, 40}; Shadow.Clip = {0, 0, 300, 300}; Shadow.BorderWidth = 4;
    auto Data = Batcher.Build({Shadow}, Text); ASSERT_EQ(Data.Instances.size(), 1u);
    EXPECT_LT(Data.Instances[0].Bounds[0], 20); EXPECT_GT(Data.Instances[0].Bounds[2], 50);
    EXPECT_EQ(Data.Instances[0].Extra[1], 50);
    FDrawElement Label = Shadow; Label.Type = EDrawType::Text; Label.Text = "AV"; Label.FontSize = 20; Label.Rotation = 1;
    Data = Batcher.Build({Label}, Text); ASSERT_EQ(Data.Instances.size(), 2u);
    EXPECT_NE(Data.Instances[0].Bounds[1], Data.Instances[1].Bounds[1]);
}
TEST(SlateIcons, OriginalVectorsRasterizeEveryRequestedSizeWithoutOverlap) {
    const auto Pixels = FSlateIcons::Rasterize(); ASSERT_EQ(Pixels.size(), FSlateIcons::AtlasSize * FSlateIcons::AtlasSize * 4);
    std::vector<FRect> Cells;
    for (const unsigned Size : {16, 20, 40}) for (const auto& Name : FSlateIcons::Names()) {
        const auto UV = FSlateIcons::UV(Name, Size); unsigned Covered = 0;
        for (const auto& Other : Cells) { const auto Overlap = UV.Intersect(Other); EXPECT_EQ(Overlap.W * Overlap.H, 0) << Name; }
        Cells.push_back(UV);
        EXPECT_LE(UV.X + UV.W, 1); EXPECT_LE(UV.Y + UV.H, 1);
        for (unsigned Y = 0; Y < Size; ++Y) for (unsigned X = 0; X < Size; ++X) {
            const unsigned I = ((static_cast<unsigned>(UV.Y * FSlateIcons::AtlasSize) + Y) * FSlateIcons::AtlasSize + static_cast<unsigned>(UV.X * FSlateIcons::AtlasSize) + X) * 4;
            ASSERT_LT(I + 3, Pixels.size()); Covered += Pixels[I + 3] > 0;
        }
        EXPECT_GT(Covered, 0u) << Name;
    }
}
TEST(SlateRendering, SharedShaderUsesMobileUniformChunksAtlasAndPushAbi) {
    const auto Shader = FSlateRenderer::CompileShaders(); ASSERT_TRUE(Shader.IsValid()) << Shader.Error;
    EXPECT_EQ(Shader.Vertex.PushSize, 32u); EXPECT_EQ(Shader.Vertex.Bindings.size(), 1u); EXPECT_EQ(Shader.Fragment.Bindings.size(), 1u);
    ASSERT_EQ(Shader.Vertex.Bindings.size(), 1u);
    EXPECT_EQ(Shader.Vertex.Bindings[0].Kind, 0u); // UBO, supported even with zero vertex SSBO blocks.
    for (const auto& Binding : Shader.Fragment.Bindings) EXPECT_NE(Binding.Kind, 2u);
    ASSERT_EQ(Shader.Fragment.Bindings.size(), 1u); EXPECT_EQ(Shader.Fragment.Bindings[0].Kind, 1u); // Atlas only; no per-pixel UBO reads.
    EXPECT_EQ(FSlateRenderer::InstancesPerChunk, 64u);
    EXPECT_EQ(Shader.Vertex.Gles.find("readonly buffer"), std::string::npos);
}
TEST(SlateRendering, FontMeasuredGalleryKeepsTreeVisibleAtTwoHundredPercentPhoneScale) {
    FSlateText Text; Fonts(Text); FSlateText::Set(&Text);
    FWidgetGallery Gallery; FDrawList Draw;
    Gallery.Frame({380, 136}, 1.0 / 60, Draw);
    EXPECT_GT(Gallery.GetTree()->GetGeometry().Bounds.H, 30);
    EXPECT_LT(Gallery.GetTree()->GetLiveRowCount(), 10u);
    Gallery.GetTree()->SetScrollOffset(1000); Gallery.Frame({380, 136}, 1.0 / 60, Draw);
    EXPECT_GT(Gallery.GetTree()->GetFirstVisibleIndex(), 20u);
    FSlateBatcher Batcher; const auto Data = Batcher.Build(Draw, Text, 6);
    EXPECT_FALSE(Data.Instances.empty()); EXPECT_LT(Data.Instances.size(), 5000u);
    FSlateText::Set(nullptr);
}
