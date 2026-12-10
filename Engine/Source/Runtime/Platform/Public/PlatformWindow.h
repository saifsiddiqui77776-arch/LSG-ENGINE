#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

/** Insets and surface dimensions are physical pixels, origin at top left. */
struct FSafeInsets {
    int Left = 0;
    int Top = 0;
    int Right = 0;
    int Bottom = 0;
};

/** Snapshot owned by the game thread. NativeHandle is borrowed until surface loss. */
struct FPlatformWindow {
    void* NativeHandle = nullptr;
    int Width = 0;
    int Height = 0;
    float Density = 1.0f;
    FSafeInsets SafeArea;
    std::uint64_t SurfaceGeneration = 0;
    bool bFocused = false;
    bool bResumed = false;

    void Attach(void* Handle) {
        NativeHandle = Handle;
        ++SurfaceGeneration;
    }
    void Detach() {
        NativeHandle = nullptr;
        Width = Height = 0;
    }
    void SetMetrics(int W, int H, float Scale, FSafeInsets Insets) {
        Width = std::max(0, W);
        Height = std::max(0, H);
        Density = std::isfinite(Scale) && Scale > 0 ? Scale : 1.0f;
        SafeArea.Left = std::clamp(Insets.Left, 0, Width);
        SafeArea.Right = std::clamp(Insets.Right, 0, Width - SafeArea.Left);
        SafeArea.Top = std::clamp(Insets.Top, 0, Height);
        SafeArea.Bottom = std::clamp(Insets.Bottom, 0, Height - SafeArea.Top);
    }
    [[nodiscard]] float PixelsToDp(float Pixels) const { return Pixels / Density; }
    [[nodiscard]] bool CanRender() const {
        return NativeHandle != nullptr && Width > 0 && Height > 0 && bFocused && bResumed;
    }
};
