#pragma once

#include <GLES3/gl3.h>

#include <vector>

#include "PlatformWindow.h"

/** Temporary bitmap/shape batch, independent of future UI/RHI modules.
 * Owns GL resources: Release must run with its context current, before EGL loss. */
class FInputDebugOverlay {
   public:
    FInputDebugOverlay() = default;
    ~FInputDebugOverlay() { Release(); }
    FInputDebugOverlay(const FInputDebugOverlay&) = delete;
    FInputDebugOverlay& operator=(const FInputDebugOverlay&) = delete;

    bool Begin(const FPlatformWindow& Window);
    void SetClip(int X, int Y, int Width, int Height);
    void Rect(int X, int Y, int Width, int Height, float R, float G, float B);
    void Text(const char* String, int X, int Y, int Scale);
    void End();
    void Release();

   private:
    struct FVertex {
        float X, Y, U, V, R, G, B;
    };
    static constexpr std::size_t MaxVertices = 32766;
    GLuint Program = 0;
    GLuint Texture = 0;
    GLuint Buffer = 0;
    GLuint VertexArray = 0;
    GLint SizeUniform = -1;
    int Width = 0;
    int Height = 0;
    int RightEdge = 0;
    float ClipLeft = 0, ClipTop = 0, ClipRight = 0, ClipBottom = 0;
    bool bFailed = false;
    std::vector<FVertex> Vertices;

    bool Initialize();
    void Quad(float X, float Y, float W, float H, float U0, float V0, float U1, float V1, float R,
              float G, float B);
};
