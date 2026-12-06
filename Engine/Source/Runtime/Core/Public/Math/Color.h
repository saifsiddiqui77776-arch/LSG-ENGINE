#pragma once

#include "CoreTypes.h"
#include "Math/MathUtils.h"
#include "Templates/TypeHash.h"

struct FLinearColor;

/** 8-bit-per-channel color, sRGB encoded (what textures and UI colors usually store). */
struct FColor {
    uint8 R = 0;
    uint8 G = 0;
    uint8 B = 0;
    uint8 A = 255;

    constexpr FColor() = default;
    constexpr FColor(uint8 InR, uint8 InG, uint8 InB, uint8 InA = 255)
        : R(InR), G(InG), B(InB), A(InA) {}

    friend constexpr bool operator==(const FColor& X, const FColor& Y) {
        return X.R == Y.R && X.G == Y.G && X.B == Y.B && X.A == Y.A;
    }
    friend constexpr bool operator!=(const FColor& X, const FColor& Y) { return !(X == Y); }

    /** Decodes sRGB to linear for R, G, B; alpha is already linear. */
    FLinearColor ToLinear() const;
};

/** Float color in linear space, used for lighting math and render targets. */
struct FLinearColor {
    float R = 0.0f;
    float G = 0.0f;
    float B = 0.0f;
    float A = 1.0f;

    static const FLinearColor White;
    static const FLinearColor Black;
    static const FLinearColor Red;
    static const FLinearColor Green;
    static const FLinearColor Blue;

    constexpr FLinearColor() = default;
    constexpr FLinearColor(float InR, float InG, float InB, float InA = 1.0f)
        : R(InR), G(InG), B(InB), A(InA) {}

    constexpr FLinearColor operator+(const FLinearColor& C) const {
        return {R + C.R, G + C.G, B + C.B, A + C.A};
    }
    constexpr FLinearColor operator-(const FLinearColor& C) const {
        return {R - C.R, G - C.G, B - C.B, A - C.A};
    }
    constexpr FLinearColor operator*(const FLinearColor& C) const {
        return {R * C.R, G * C.G, B * C.B, A * C.A};
    }
    constexpr FLinearColor operator*(float Scale) const {
        return {R * Scale, G * Scale, B * Scale, A * Scale};
    }

    friend constexpr bool operator==(const FLinearColor& X, const FLinearColor& Y) {
        return X.R == Y.R && X.G == Y.G && X.B == Y.B && X.A == Y.A;
    }
    friend constexpr bool operator!=(const FLinearColor& X, const FLinearColor& Y) {
        return !(X == Y);
    }

    constexpr bool Equals(const FLinearColor& C, float Tolerance = FMath::KINDA_SMALL_NUMBER) const {
        return FMath::Abs(R - C.R) <= Tolerance && FMath::Abs(G - C.G) <= Tolerance &&
               FMath::Abs(B - C.B) <= Tolerance && FMath::Abs(A - C.A) <= Tolerance;
    }

    static constexpr FLinearColor Lerp(const FLinearColor& X, const FLinearColor& Y, float Alpha) {
        return X + (Y - X) * Alpha;
    }

    /** Rec.709 luminance of the RGB part. */
    constexpr float GetLuminance() const { return 0.2126f * R + 0.7152f * G + 0.0722f * B; }

    /** Clamps to [0, 1] and encodes R, G, B as sRGB (or plain scaling if bSRGB is false). */
    FColor ToFColor(bool bSRGB = true) const;

    static float SRGBToLinear(float C);
    static float LinearToSRGB(float C);
};

inline const FLinearColor FLinearColor::White(1.0f, 1.0f, 1.0f, 1.0f);
inline const FLinearColor FLinearColor::Black(0.0f, 0.0f, 0.0f, 1.0f);
inline const FLinearColor FLinearColor::Red(1.0f, 0.0f, 0.0f, 1.0f);
inline const FLinearColor FLinearColor::Green(0.0f, 1.0f, 0.0f, 1.0f);
inline const FLinearColor FLinearColor::Blue(0.0f, 0.0f, 1.0f, 1.0f);

inline float FLinearColor::SRGBToLinear(float C) {
    C = FMath::Clamp(C, 0.0f, 1.0f);
    return C <= 0.04045f ? C / 12.92f : FMath::Pow((C + 0.055f) / 1.055f, 2.4f);
}

inline float FLinearColor::LinearToSRGB(float C) {
    C = FMath::Clamp(C, 0.0f, 1.0f);
    return C <= 0.0031308f ? C * 12.92f : 1.055f * FMath::Pow(C, 1.0f / 2.4f) - 0.055f;
}

inline FLinearColor FColor::ToLinear() const {
    return FLinearColor(FLinearColor::SRGBToLinear(static_cast<float>(R) / 255.0f),
                        FLinearColor::SRGBToLinear(static_cast<float>(G) / 255.0f),
                        FLinearColor::SRGBToLinear(static_cast<float>(B) / 255.0f),
                        static_cast<float>(A) / 255.0f);
}

inline FColor FLinearColor::ToFColor(bool bSRGB) const {
    auto ToByte = [](float V) -> uint8 {
        return static_cast<uint8>(FMath::FloorToInt(FMath::Clamp(V, 0.0f, 1.0f) * 255.0f + 0.5f));
    };
    const float Rs = bSRGB ? LinearToSRGB(R) : R;
    const float Gs = bSRGB ? LinearToSRGB(G) : G;
    const float Bs = bSRGB ? LinearToSRGB(B) : B;
    return FColor(ToByte(Rs), ToByte(Gs), ToByte(Bs), ToByte(A));
}

inline uint32 GetTypeHash(const FColor& C) {
    return GetTypeHash(static_cast<uint32>(C.R) | (static_cast<uint32>(C.G) << 8) |
                       (static_cast<uint32>(C.B) << 16) | (static_cast<uint32>(C.A) << 24));
}

inline uint32 GetTypeHash(const FLinearColor& C) {
    return HashCombine(HashCombine(GetTypeHash(C.R), GetTypeHash(C.G)),
                       HashCombine(GetTypeHash(C.B), GetTypeHash(C.A)));
}
