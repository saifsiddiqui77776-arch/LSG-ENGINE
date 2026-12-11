#include "SlateText.h"

#include "Assert.h"
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_MODULE_H
#include FT_MULTIPLE_MASTERS_H
#include <hb-ft.h>
#include <SheenBidi/SheenBidi.h>

#include <algorithm>
#include <fstream>
#include <map>
#include <thread>
#include <unordered_map>

namespace LSG::Slate {
namespace {
thread_local FSlateText* ActiveText = nullptr;
struct FFont {
    std::vector<std::uint8_t> Bytes;
    FT_Face Face = nullptr;
    hb_font_t* Font = nullptr;
    ~FFont() { if (Font) hb_font_destroy(Font); if (Face) FT_Done_Face(Face); }
};
struct FBufferDeleter { void operator()(hb_buffer_t* B) const { hb_buffer_destroy(B); } };
struct FVariationDeleter {
    FT_Library Library;
    void operator()(FT_MM_Var* V) const { FT_Done_MM_Var(Library, V); }
};
struct FAlgorithmDeleter { void operator()(const _SBAlgorithm* A) const { SBAlgorithmRelease(A); } };
struct FParagraphDeleter { void operator()(const _SBParagraph* P) const { SBParagraphRelease(P); } };
struct FLineDeleter { void operator()(const _SBLine* L) const { SBLineRelease(L); } };
struct FCodepoint { std::uint32_t Value; std::size_t Start, End; hb_script_t Script; unsigned Face = 0; };
std::vector<FCodepoint> Decode(const std::string& Text) {
    std::vector<FCodepoint> Result;
    SBCodepointSequence Seq{SBStringEncodingUTF8, Text.data(), Text.size()};
    SBUInteger Index = 0;
    auto* Unicode = hb_unicode_funcs_get_default();
    while (Index < Text.size()) {
        const auto Start = Index;
        auto C = SBCodepointSequenceGetCodepointAt(&Seq, &Index);
        if (C > 0x10ffff) C = 0xfffd;
        Result.push_back({C, Start, Index, hb_unicode_script(Unicode, C)});
    }
    return Result;
}
bool WeakScript(hb_script_t Script) { return Script == HB_SCRIPT_COMMON || Script == HB_SCRIPT_INHERITED || Script == HB_SCRIPT_UNKNOWN; }
}
struct FSlateText::FImpl {
    FT_Library Library = nullptr;
    std::thread::id Thread = std::this_thread::get_id();
    std::vector<std::unique_ptr<FFont>> Fonts;
    std::map<std::pair<std::string, unsigned>, FShapedText> Shapes;
    std::size_t ShapeBytes = 0;
    std::unordered_map<std::uint64_t, FAtlasGlyph> Glyphs;
    std::vector<FAtlasPage> Pages;
    unsigned X = 1, Y = 1, RowHeight = 0;
    unsigned PageSize = AtlasSize, PageLimit = MaxPages;
    std::uint64_t AtlasRevision = 0;
    bool bAtlasFull = false;
    void Check() const { check(Thread == std::this_thread::get_id()); }
    ~FImpl() { Fonts.clear(); if (Library) FT_Done_FreeType(Library); }
};
FSlateText::FSlateText(unsigned InAtlasSize, unsigned InMaxPages) : Impl(std::make_unique<FImpl>()) {
    Impl->PageSize = std::clamp(InAtlasSize, 64u, AtlasSize); Impl->PageLimit = std::clamp(InMaxPages, 1u, MaxPages);
    if (!FT_Init_FreeType(&Impl->Library)) {
        unsigned Value = Spread; FT_Property_Set(Impl->Library, "bsdf", "spread", &Value);
    }
}
FSlateText::~FSlateText() { Impl->Check(); if (ActiveText == this) ActiveText = nullptr; }
FSlateText* FSlateText::Get() { return ActiveText; }
void FSlateText::Set(FSlateText* Text) { if (Text) Text->Impl->Check(); ActiveText = Text; }
std::size_t FSlateText::GetFontCount() const { Impl->Check(); return Impl->Fonts.size(); }
unsigned FSlateText::GetAtlasSize() const { Impl->Check(); return Impl->PageSize; }
bool FSlateText::IsAtlasFull() const { Impl->Check(); return Impl->bAtlasFull; }
bool FSlateText::LoadFont(const std::string& Path) {
    std::ifstream Stream(Path, std::ios::binary | std::ios::ate);
    if (!Stream || Stream.tellg() <= 0 || Stream.tellg() > 32 * 1024 * 1024) return false;
    std::vector<std::uint8_t> Bytes(static_cast<std::size_t>(Stream.tellg()));
    Stream.seekg(0); Stream.read(reinterpret_cast<char*>(Bytes.data()), static_cast<std::streamsize>(Bytes.size()));
    return Stream && AddFont(std::move(Bytes));
}
bool FSlateText::AddFont(std::vector<std::uint8_t> Bytes) {
    Impl->Check();
    if (!Impl->Library || Bytes.empty() || Bytes.size() > 32 * 1024 * 1024 || Impl->Fonts.size() >= 16) return false;
    auto Font = std::make_unique<FFont>(); Font->Bytes = std::move(Bytes);
    if (FT_New_Memory_Face(Impl->Library, Font->Bytes.data(), static_cast<FT_Long>(Font->Bytes.size()), 0, &Font->Face)) return false;
    if (FT_HAS_MULTIPLE_MASTERS(Font->Face)) {
        FT_MM_Var* Raw = nullptr;
        if (FT_Get_MM_Var(Font->Face, &Raw)) return false;
        std::unique_ptr<FT_MM_Var, FVariationDeleter> Axes(Raw, FVariationDeleter{Impl->Library});
        std::vector<FT_Fixed> Coordinates;
        for (FT_UInt I = 0; I < Axes->num_axis; ++I) {
            const auto& Axis = Axes->axis[I];
            Coordinates.push_back(Axis.tag == FT_MAKE_TAG('w', 'g', 'h', 't')
                ? std::clamp<FT_Fixed>(400L * 65536, Axis.minimum, Axis.maximum) : Axis.def);
        }
        if (FT_Set_Var_Design_Coordinates(Font->Face, Axes->num_axis, Coordinates.data())) return false;
    }
    if (FT_Set_Pixel_Sizes(Font->Face, 0, RasterSize)) return false;
    Font->Font = hb_ft_font_create_referenced(Font->Face);
    hb_ft_font_set_load_flags(Font->Font, FT_LOAD_NO_HINTING | FT_LOAD_NO_BITMAP);
    Impl->Fonts.push_back(std::move(Font)); Impl->Shapes.clear(); Impl->ShapeBytes = 0; return true;
}
const FShapedText& FSlateText::Shape(const std::string& Text, float Size) {
    Impl->Check();
    const unsigned Quantized = static_cast<unsigned>(std::clamp(std::isfinite(Size) ? Size : 12.0f, 1.0f, 256.0f) * 64);
    const auto Key = std::make_pair(Text.substr(0, 65536), Quantized);
    if (auto It = Impl->Shapes.find(Key); It != Impl->Shapes.end()) return It->second;
    // Bounded cache; references are valid until the next Shape/AddFont call.
    if (Impl->Shapes.size() >= 2048 || Impl->ShapeBytes >= 8 * 1024 * 1024) { Impl->Shapes.clear(); Impl->ShapeBytes = 0; }
    auto& Out = Impl->Shapes[Key];
    const auto& Input = Key.first;
    if (Input.empty() || Impl->Fonts.empty()) return Out;
    auto Points = Decode(Input);
    for (auto& P : Points) {
        if (P.Value < 32) continue;
        bool bFound = false;
        for (unsigned F = 0; F < Impl->Fonts.size(); ++F) if (FT_Get_Char_Index(Impl->Fonts[F]->Face, P.Value)) { P.Face = F; bFound = true; break; }
        if (!bFound && P.Value != 0x200c && P.Value != 0x200d && !(P.Value >= 0x202a && P.Value <= 0x2069)) Out.bMissingGlyphs = true;
    }
    SBCodepointSequence Seq{SBStringEncodingUTF8, Input.data(), Input.size()};
    std::unique_ptr<const _SBAlgorithm, FAlgorithmDeleter> Algorithm(SBAlgorithmCreate(&Seq));
    if (!Algorithm) return Out;
    const float Factor = static_cast<float>(Quantized) / (64.0f * RasterSize);
    float Baseline = 0;
    for (std::size_t ParagraphStart = 0; ParagraphStart < Input.size();) {
        std::unique_ptr<const _SBParagraph, FParagraphDeleter> Paragraph(SBAlgorithmCreateParagraph(Algorithm.get(), ParagraphStart, Input.size() - ParagraphStart, SBLevelDefaultLTR));
        if (!Paragraph) break;
        const auto Length = SBParagraphGetLength(Paragraph.get());
        if (!Length) break;
        std::unique_ptr<const _SBLine, FLineDeleter> Line(SBParagraphCreateLine(Paragraph.get(), ParagraphStart, Length));
        float Pen = 0;
        if (Line) for (SBUInteger R = 0; R < SBLineGetRunCount(Line.get()); ++R) {
            const auto Run = SBLineGetRunsPtr(Line.get())[R];
            struct FSegment { std::size_t Start, End; unsigned Face; hb_script_t Script; };
            std::vector<FSegment> Segments;
            hb_script_t Script = HB_SCRIPT_LATIN;
            for (const auto& P : Points) if (P.Start >= Run.offset && P.Start < Run.offset + Run.length && !WeakScript(P.Script)) { Script = P.Script; break; }
            unsigned LastFace = 0;
            for (auto& P : Points) {
                if (P.Start < Run.offset || P.Start >= Run.offset + Run.length || P.Value == '\r' || P.Value == '\n') continue;
                const bool bWeak = WeakScript(P.Script);
                if (!bWeak) Script = P.Script;
                if ((P.Script == HB_SCRIPT_INHERITED || P.Value == 0x200d || P.Value == 0x200c || P.Value == ' ') && !Segments.empty()) P.Face = LastFace;
                if (Segments.empty() || Segments.back().Face != P.Face || Segments.back().Script != Script)
                    Segments.push_back({P.Start, P.End, P.Face, Script});
                else Segments.back().End = P.End;
                LastFace = P.Face;
            }
            if (Run.level & 1) std::reverse(Segments.begin(), Segments.end());
            for (const auto& S : Segments) {
                std::unique_ptr<hb_buffer_t, FBufferDeleter> Buffer(hb_buffer_create());
                hb_buffer_add_utf8(Buffer.get(), Input.data(), static_cast<int>(Input.size()), static_cast<unsigned>(S.Start), static_cast<int>(S.End - S.Start));
                hb_buffer_set_direction(Buffer.get(), Run.level & 1 ? HB_DIRECTION_RTL : HB_DIRECTION_LTR);
                hb_buffer_set_script(Buffer.get(), S.Script);
                hb_buffer_set_language(Buffer.get(), hb_language_from_string("und", -1));
                hb_buffer_set_cluster_level(Buffer.get(), HB_BUFFER_CLUSTER_LEVEL_MONOTONE_GRAPHEMES);
                hb_shape(Impl->Fonts[S.Face]->Font, Buffer.get(), nullptr, 0);
                unsigned Count = 0;
                const auto* Info = hb_buffer_get_glyph_infos(Buffer.get(), &Count);
                const auto* Pos = hb_buffer_get_glyph_positions(Buffer.get(), &Count);
                for (unsigned I = 0; I < Count; ++I) {
                    const float Advance = Pos[I].x_advance / 64.0f * Factor;
                    Out.Glyphs.push_back({Info[I].codepoint, Info[I].cluster, S.Face, Pen + Pos[I].x_offset / 64.0f * Factor, Baseline - Pos[I].y_offset / 64.0f * Factor, Advance});
                    Pen += Advance;
                }
            }
        }
        Out.Size.X = std::max(Out.Size.X, Pen);
        Baseline += static_cast<float>(Quantized) / 64 * 1.5f;
        ParagraphStart += Length;
    }
    Out.Size.Y = Baseline;
    Impl->ShapeBytes += Input.size() + Out.Glyphs.size() * sizeof(FShapedGlyph);
    return Out;
}
FAtlasGlyph FSlateText::GetGlyph(std::uint32_t Face, std::uint32_t Glyph) {
    Impl->Check();
    const std::uint64_t Key = (static_cast<std::uint64_t>(Face) << 32) | Glyph;
    if (auto It = Impl->Glyphs.find(Key); It != Impl->Glyphs.end()) return It->second;
    FAtlasGlyph Result;
    if (Face >= Impl->Fonts.size()) return Result;
    auto Font = Impl->Fonts[Face]->Face;
    // Rasterize the nonzero fill first, then generate a distance field from it.
    // This handles intersecting contours without FreeType's unsafe outline-overlap path.
    if (FT_Load_Glyph(Font, Glyph, FT_LOAD_NO_HINTING | FT_LOAD_NO_BITMAP) ||
        FT_Render_Glyph(Font->glyph, FT_RENDER_MODE_NORMAL) ||
        FT_Render_Glyph(Font->glyph, FT_RENDER_MODE_SDF)) return Result;
    const auto& Bitmap = Font->glyph->bitmap;
    const unsigned W = Bitmap.width, H = Bitmap.rows;
    const unsigned Size = Impl->PageSize;
    if (!W || !H || W + 2 >= Size || H + 2 >= Size) return Result;
    if (Impl->X + W + 1 >= Size) { Impl->X = 1; Impl->Y += Impl->RowHeight + 1; Impl->RowHeight = 0; }
    if (Impl->Pages.empty() || Impl->Y + H + 1 >= Size) {
        if (Impl->Pages.size() == Impl->PageLimit) { Impl->bAtlasFull = true; return Result; }
        Impl->Pages.push_back({std::vector<std::uint8_t>(Size * Size * 4, 0), 0});
        Impl->X = Impl->Y = 1; Impl->RowHeight = 0;
    }
    auto& Page = Impl->Pages.back();
    for (unsigned Y = 0; Y < H; ++Y) for (unsigned X = 0; X < W; ++X) {
        const auto Index = ((Impl->Y + Y) * Size + Impl->X + X) * 4;
        const auto* Row = Bitmap.buffer + (Bitmap.pitch >= 0 ? Y : H - 1 - Y) * static_cast<unsigned>(std::abs(Bitmap.pitch));
        Page.Pixels[Index] = Page.Pixels[Index + 1] = Page.Pixels[Index + 2] = Row[X]; Page.Pixels[Index + 3] = 255;
    }
    Result = {{static_cast<float>(Impl->X) / Size, static_cast<float>(Impl->Y) / Size, static_cast<float>(W) / Size, static_cast<float>(H) / Size}, static_cast<float>(W), static_cast<float>(H), static_cast<float>(Font->glyph->bitmap_left), static_cast<float>(Font->glyph->bitmap_top), static_cast<std::uint32_t>(Impl->Pages.size() - 1)};
    Impl->X += W + 1; Impl->RowHeight = std::max(Impl->RowHeight, H); Page.Revision = ++Impl->AtlasRevision;
    Impl->Glyphs.emplace(Key, Result); return Result;
}
const std::vector<FAtlasPage>& FSlateText::GetPages() const { Impl->Check(); return Impl->Pages; }
void FSlateText::ResetAtlas() { Impl->Check(); Impl->Pages.clear(); Impl->Glyphs.clear(); Impl->X = Impl->Y = 1; Impl->RowHeight = 0; Impl->bAtlasFull = false; }
} // namespace LSG::Slate
