#include "SlateIcons.h"
#include <array>

namespace LSG::Slate {
namespace {
struct FStroke { float X, Y, U, V; };
using FIcon = std::vector<FStroke>;
const std::vector<FIcon>& Vectors() {
    static const std::vector<FIcon> Icons{
        {{.18f,.15f,.82f,.15f},{.82f,.15f,.82f,.85f},{.82f,.85f,.18f,.85f},{.18f,.85f,.18f,.15f},{.32f,.15f,.32f,.42f},{.32f,.42f,.68f,.42f},{.68f,.42f,.68f,.15f},{.32f,.85f,.32f,.62f},{.32f,.62f,.68f,.62f},{.68f,.62f,.68f,.85f}},
        {{.14f,.3f,.4f,.3f},{.4f,.3f,.5f,.42f},{.5f,.42f,.88f,.42f},{.88f,.42f,.8f,.83f},{.8f,.83f,.14f,.83f},{.14f,.83f,.14f,.3f}},
        {{.32f,.2f,.8f,.5f},{.8f,.5f,.32f,.8f},{.32f,.8f,.32f,.2f}},
        {{.25f,.25f,.75f,.25f},{.75f,.25f,.75f,.75f},{.75f,.75f,.25f,.75f},{.25f,.75f,.25f,.25f}},
        {{.2f,.5f,.8f,.5f},{.5f,.2f,.5f,.8f}},
        {{.25f,.25f,.75f,.75f},{.25f,.75f,.75f,.25f}},
        {{.2f,.52f,.43f,.75f},{.43f,.75f,.82f,.25f}},
        {{.25f,.38f,.5f,.65f},{.5f,.65f,.75f,.38f}},
        {{.35f,.2f,.65f,.5f},{.65f,.5f,.35f,.8f}},
        {{.15f,.5f,.5f,.24f},{.5f,.24f,.85f,.5f},{.85f,.5f,.5f,.76f},{.5f,.76f,.15f,.5f},{.4f,.5f,.6f,.5f}},
        {{.3f,.48f,.3f,.3f},{.3f,.3f,.5f,.15f},{.5f,.15f,.7f,.3f},{.7f,.3f,.7f,.48f},{.2f,.48f,.8f,.48f},{.8f,.48f,.8f,.85f},{.8f,.85f,.2f,.85f},{.2f,.85f,.2f,.48f}},
        {{.15f,.2f,.45f,.2f},{.45f,.2f,.45f,.42f},{.45f,.42f,.15f,.42f},{.15f,.42f,.15f,.2f},{.55f,.58f,.85f,.58f},{.85f,.58f,.85f,.8f},{.85f,.8f,.55f,.8f},{.55f,.8f,.55f,.58f},{.45f,.31f,.7f,.31f},{.7f,.31f,.7f,.58f}},
        {{.18f,.5f,.82f,.5f},{.5f,.18f,.5f,.82f},{.18f,.5f,.3f,.38f},{.18f,.5f,.3f,.62f},{.82f,.5f,.7f,.38f},{.82f,.5f,.7f,.62f},{.5f,.18f,.38f,.3f},{.5f,.18f,.62f,.3f},{.5f,.82f,.38f,.7f},{.5f,.82f,.62f,.7f}},
        {{.2f,.2f,.8f,.2f},{.8f,.2f,.8f,.8f},{.8f,.8f,.2f,.8f},{.2f,.8f,.2f,.2f},{.5f,.2f,.5f,.8f},{.2f,.5f,.8f,.5f}},
        {{.22f,.3f,.7f,.3f},{.7f,.3f,.82f,.5f},{.82f,.5f,.7f,.75f},{.7f,.75f,.3f,.75f},{.3f,.75f,.18f,.55f},{.22f,.3f,.22f,.52f},{.22f,.3f,.42f,.3f}},
        {{.2f,.35f,.8f,.35f},{.2f,.65f,.8f,.65f},{.35f,.2f,.35f,.5f},{.65f,.5f,.65f,.8f}}
    };
    return Icons;
}
float Distance(float X, float Y, FStroke S) {
    const float DX = S.U - S.X, DY = S.V - S.Y;
    const float T = std::clamp(((X - S.X) * DX + (Y - S.Y) * DY) / std::max(0.0001f, DX * DX + DY * DY), 0.0f, 1.0f);
    return std::hypot(X - S.X - T * DX, Y - S.Y - T * DY);
}
}
std::vector<std::string> FSlateIcons::Names() { return {"Save", "Folder", "Play", "Stop", "Add", "Close", "Check", "Down", "Right", "Eye", "Lock", "Graph", "Move", "Grid", "Reset", "Settings"}; }
FRect FSlateIcons::UV(const std::string& Name, unsigned Size) {
    const auto N = Names(); const auto It = std::find(N.begin(), N.end(), Name);
    if (It == N.end()) return {0, 0, 16.0f / AtlasSize, 16.0f / AtlasSize};
    const unsigned I = static_cast<unsigned>(It - N.begin()), S = Size <= 16 ? 16 : Size <= 20 ? 20 : 40;
    const unsigned Y = S == 16 ? 16 : S == 20 ? 34 : 78;
    const unsigned Cols = AtlasSize / (S + 2);
    return {static_cast<float>((I % Cols) * (S + 2)) / AtlasSize, static_cast<float>(Y + (I / Cols) * (S + 2)) / AtlasSize, static_cast<float>(S) / AtlasSize, static_cast<float>(S) / AtlasSize};
}
std::vector<std::uint8_t> FSlateIcons::Rasterize() {
    std::vector<std::uint8_t> Pixels(AtlasSize * AtlasSize * 4, 0);
    for (unsigned Y = 0; Y < 16; ++Y) for (unsigned X = 0; X < 16; ++X) {
        const unsigned I = (Y * AtlasSize + X) * 4; const auto V = ((X / 4 + Y / 4) % 2) ? 190 : 70;
        Pixels[I] = Pixels[I + 1] = Pixels[I + 2] = static_cast<std::uint8_t>(V); Pixels[I + 3] = 255;
    }
    const auto N = Names();
    for (const unsigned Size : {16, 20, 40}) for (unsigned Icon = 0; Icon < N.size(); ++Icon) {
        const auto R = UV(N[Icon], Size); const unsigned Left = static_cast<unsigned>(R.X * AtlasSize), Top = static_cast<unsigned>(R.Y * AtlasSize);
        for (unsigned Y = 0; Y < Size; ++Y) for (unsigned X = 0; X < Size; ++X) {
            unsigned Covered = 0;
            for (unsigned SY = 0; SY < 4; ++SY) for (unsigned SX = 0; SX < 4; ++SX) {
                const float PX = (X + (SX + .5f) / 4) / Size, PY = (Y + (SY + .5f) / 4) / Size;
                bool bHit = false; for (const auto& Stroke : Vectors()[Icon]) bHit |= Distance(PX, PY, Stroke) < .045f;
                Covered += bHit;
            }
            const unsigned I = ((Top + Y) * AtlasSize + Left + X) * 4;
            Pixels[I] = Pixels[I + 1] = Pixels[I + 2] = 255; Pixels[I + 3] = static_cast<std::uint8_t>(Covered * 255 / 16);
        }
    }
    return Pixels;
}
} // namespace LSG::Slate
