#pragma once

#include <algorithm>
#include <cmath>

namespace LSG::Slate {
struct FVector2 {
    float X = 0, Y = 0;
    bool operator==(const FVector2&) const = default;
};
struct FMargin {
    float Left = 0, Top = 0, Right = 0, Bottom = 0;
    explicit FMargin(float All = 0) : Left(All), Top(All), Right(All), Bottom(All) {}
    FMargin(float L, float T, float R, float B) : Left(L), Top(T), Right(R), Bottom(B) {}
};
struct FRect {
    float X = 0, Y = 0, W = 0, H = 0;
    bool operator==(const FRect&) const = default;
    bool Contains(FVector2 P) const { return P.X >= X && P.Y >= Y && P.X < X + W && P.Y < Y + H; }
    FRect Intersect(FRect R) const {
        const float L = std::max(X, R.X), T = std::max(Y, R.Y);
        return {L, T, std::max(0.0f, std::min(X + W, R.X + R.W) - L),
                std::max(0.0f, std::min(Y + H, R.Y + R.H) - T)};
    }
    FRect Inset(FMargin M) const {
        return {X + M.Left, Y + M.Top, std::max(0.0f, W - M.Left - M.Right),
                std::max(0.0f, H - M.Top - M.Bottom)};
    }
};
struct FGeometry {
    FRect Bounds;
    FRect Clip;
    float Scale = 1;
    FVector2 AbsoluteToLocal(FVector2 P) const { return {(P.X - Bounds.X) / Scale, (P.Y - Bounds.Y) / Scale}; }
};
struct FColor {
    float R = 0.15f, G = 0.17f, B = 0.20f, A = 1;
};
inline float FiniteNonnegative(float Value) { return std::isfinite(Value) ? std::max(0.0f, Value) : 0.0f; }
} // namespace LSG::Slate
