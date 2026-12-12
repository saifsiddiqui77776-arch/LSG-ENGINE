#include "SlateBatcher.h"
#include "SlateIcons.h"

namespace LSG::Slate {
void FSlateBatcher::Quad(const FDrawElement& E, FRect B, FRect UV, int Texture, float Mode, float Scale, FVector2 Offset) {
    if (Data.Instances.size() >= MaxInstances || B.W <= 0 || B.H <= 0 || E.Clip.W <= 0 || E.Clip.H <= 0) return;
    const auto Rect = [Scale, Offset](FRect R) { return std::array<float, 4>{R.X * Scale + Offset.X, R.Y * Scale + Offset.Y, R.W * Scale, R.H * Scale}; };
    FSlateInstance I;
    if (Mode == 3) {
        const float Padding = std::max(1.0f, E.BorderWidth) * 3;
        I.Extra = {std::max(1.0f, E.BorderWidth) * Scale, B.W * Scale, B.H * Scale, 0};
        B = {B.X - Padding, B.Y - Padding, B.W + 2 * Padding, B.H + 2 * Padding};
    }
    I.Bounds = Rect(B); I.UV = {UV.X, UV.Y, UV.W, UV.H};
    I.Color = {E.Color.R, E.Color.G, E.Color.B, E.Color.A};
    const auto C = E.EndColor.A > 0 ? E.EndColor : E.Color;
    I.EndColor = {C.R, C.G, C.B, C.A};
    I.Params = {E.Radius * Scale, E.BorderWidth * Scale, Mode, E.ClipRadius * Scale};
    I.Transform = {std::cos(E.Rotation), std::sin(E.Rotation), 0, 0};
    I.Clip = Rect(E.Clip); I.RoundedClip = Rect(E.RoundedClip);
    const FRect Scissor{I.Clip[0], I.Clip[1], I.Clip[2], I.Clip[3]};
    const FRect Mask{I.RoundedClip[0], I.RoundedClip[1], I.RoundedClip[2], I.RoundedClip[3]};
    if (Data.Batches.empty() || Data.Batches.back().Texture != Texture || !(Data.Batches.back().Scissor == Scissor) || !(Data.Batches.back().Mask == Mask) || Data.Batches.back().MaskRadius != E.ClipRadius * Scale)
        Data.Batches.push_back({static_cast<std::uint32_t>(Data.Instances.size()), 0, Texture, Scissor, Mask, E.ClipRadius * Scale});
    ++Data.Batches.back().Count; Data.Instances.push_back(I);
}
FSlateBatchData FSlateBatcher::Build(const FDrawList& Draw, FSlateText& Text, float Scale, FVector2 Offset) {
    Data = {};
    if (Text.IsAtlasFull()) Text.ResetAtlas();
    if (!std::isfinite(Scale) || Scale <= 0) return {};
    for (const auto& E : Draw) {
        if (!std::isfinite(E.Bounds.X) || !std::isfinite(E.Bounds.Y) || !std::isfinite(E.Bounds.W) || !std::isfinite(E.Bounds.H) || !std::isfinite(E.Rotation) ||
            !std::isfinite(E.Clip.X) || !std::isfinite(E.Clip.Y) || !std::isfinite(E.Clip.W) || !std::isfinite(E.Clip.H)) continue;
        if (E.Type == EDrawType::Text) {
            const float FontSize = std::clamp(std::isfinite(E.FontSize) ? E.FontSize : 12.0f, 1.0f, 256.0f);
            const auto& Shaped = Text.Shape(E.Text, FontSize);
            const float Factor = FontSize / FSlateText::RasterSize;
            for (const auto& G : Shaped.Glyphs) {
                const auto Atlas = Text.GetGlyph(G.Face, G.Glyph);
                auto Glyph = E; Glyph.Radius = Glyph.BorderWidth = 0;
                FRect B{E.Bounds.X + G.X + Atlas.Left * Factor, E.Bounds.Y + FontSize + G.Y - Atlas.Top * Factor, Atlas.Width * Factor, Atlas.Height * Factor};
                if (E.Rotation != 0) {
                    const float CX = E.Bounds.X + E.Bounds.W / 2, CY = E.Bounds.Y + E.Bounds.H / 2;
                    const float X = B.X + B.W / 2 - CX, Y = B.Y + B.H / 2 - CY;
                    B.X = CX + X * std::cos(E.Rotation) - Y * std::sin(E.Rotation) - B.W / 2;
                    B.Y = CY + X * std::sin(E.Rotation) + Y * std::cos(E.Rotation) - B.H / 2;
                }
                Quad(Glyph, B, Atlas.UV, static_cast<int>(Atlas.Page), 1, Scale, Offset);
            }
        } else if (E.Type == EDrawType::Spline) {
            auto Curve = E; Curve.Radius = 0;
            auto P = E.Bounds; FVector2 Last{P.X, P.Y};
            for (int S = 1; S <= 64; ++S) {
                const float T = S / 64.0f, U = 1 - T;
                const FVector2 Next{U * U * U * P.X + 3 * U * U * T * E.Control1.X + 3 * U * T * T * E.Control2.X + T * T * T * E.End.X,
                                    U * U * U * P.Y + 3 * U * U * T * E.Control1.Y + 3 * U * T * T * E.Control2.Y + T * T * T * E.End.Y};
                const float DX = Next.X - Last.X, DY = Next.Y - Last.Y, Length = std::hypot(DX, DY), Width = std::max(1.0f, E.BorderWidth);
                Curve.Rotation = std::atan2(DY, DX); Curve.BorderWidth = 0;
                Quad(Curve, {(Last.X + Next.X - Length) / 2, (Last.Y + Next.Y - Width) / 2, Length + 0.5f, Width}, {}, -1, 0, Scale, Offset); Last = Next;
            }
        } else if (E.Type == EDrawType::NineSlice) {
            const auto B = E.Bounds;
            const float L = std::clamp(E.Slice.Left, 0.0f, B.W / 2), R = std::clamp(E.Slice.Right, 0.0f, B.W / 2);
            const float T = std::clamp(E.Slice.Top, 0.0f, B.H / 2), Bottom = std::clamp(E.Slice.Bottom, 0.0f, B.H / 2);
            const float X[] = {B.X, B.X + L, B.X + B.W - R, B.X + B.W}, Y[] = {B.Y, B.Y + T, B.Y + B.H - Bottom, B.Y + B.H};
            const float U[] = {E.UV.X, E.UV.X + E.UV.W / 3, E.UV.X + E.UV.W * 2 / 3, E.UV.X + E.UV.W};
            const float V[] = {E.UV.Y, E.UV.Y + E.UV.H / 3, E.UV.Y + E.UV.H * 2 / 3, E.UV.Y + E.UV.H};
            for (int Row = 0; Row < 3; ++Row) for (int Col = 0; Col < 3; ++Col)
                Quad(E, {X[Col], Y[Row], X[Col + 1] - X[Col], Y[Row + 1] - Y[Row]}, {U[Col], V[Row], U[Col + 1] - U[Col], V[Row + 1] - V[Row]}, -2, 2, Scale, Offset);
        } else {
            auto UV = E.UV;
            if (E.Type == EDrawType::Image) UV = FSlateIcons::UV(E.Resource, static_cast<unsigned>(std::max(E.Bounds.W, E.Bounds.H) * Scale));
            Quad(E, E.Bounds, UV, E.Type == EDrawType::Image ? -2 : -1, E.Type == EDrawType::Image ? 2 : E.Type == EDrawType::Shadow ? 3 : 0, Scale, Offset);
        }
    }
    return std::move(Data);
}
} // namespace LSG::Slate
