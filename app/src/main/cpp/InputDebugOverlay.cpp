#include "InputDebugOverlay.h"

#include <algorithm>
#include <array>
#include <cstddef>

#include "Logging.h"

namespace {
// Original 5x7 diagnostic alphabet, packed into a tiny nearest-filtered atlas.
constexpr std::uint8_t Glyphs[][7] = {
    {14, 17, 19, 21, 25, 17, 14}, {4, 12, 4, 4, 4, 4, 14},      {14, 17, 1, 2, 4, 8, 31},
    {30, 1, 1, 14, 1, 1, 30},     {2, 6, 10, 18, 31, 2, 2},     {31, 16, 16, 30, 1, 1, 30},
    {14, 16, 16, 30, 17, 17, 14}, {31, 1, 2, 4, 8, 8, 8},       {14, 17, 17, 14, 17, 17, 14},
    {14, 17, 17, 15, 1, 1, 14},   {14, 17, 17, 31, 17, 17, 17}, {30, 17, 17, 30, 17, 17, 30},
    {14, 17, 16, 16, 16, 17, 14}, {30, 17, 17, 17, 17, 17, 30}, {31, 16, 16, 30, 16, 16, 31},
    {31, 16, 16, 30, 16, 16, 16}, {14, 17, 16, 23, 17, 17, 15}, {17, 17, 17, 31, 17, 17, 17},
    {14, 4, 4, 4, 4, 4, 14},      {7, 2, 2, 2, 18, 18, 12},     {17, 18, 20, 24, 20, 18, 17},
    {16, 16, 16, 16, 16, 16, 31}, {17, 27, 21, 21, 17, 17, 17}, {17, 25, 21, 19, 17, 17, 17},
    {14, 17, 17, 17, 17, 17, 14}, {30, 17, 17, 30, 16, 16, 16}, {14, 17, 17, 17, 21, 18, 13},
    {30, 17, 17, 30, 20, 18, 17}, {15, 16, 16, 14, 1, 1, 30},   {31, 4, 4, 4, 4, 4, 4},
    {17, 17, 17, 17, 17, 17, 14}, {17, 17, 17, 17, 17, 10, 4},  {17, 17, 17, 21, 21, 21, 10},
    {17, 17, 10, 4, 10, 17, 17},  {17, 17, 10, 4, 4, 4, 4},     {31, 1, 2, 4, 8, 16, 31},
    {0, 0, 0, 0, 0, 0, 4},        {0, 0, 0, 14, 0, 0, 0},       {0, 0, 4, 0, 0, 4, 0}};
GLuint Compile(GLenum Type, const char* Source) {
    const GLuint Shader = glCreateShader(Type);
    if (Shader == 0) return 0;
    glShaderSource(Shader, 1, &Source, nullptr);
    glCompileShader(Shader);
    GLint bCompiled = GL_FALSE;
    glGetShaderiv(Shader, GL_COMPILE_STATUS, &bCompiled);
    if (bCompiled == GL_TRUE) return Shader;
    std::array<char, 1024> Info{};
    glGetShaderInfoLog(Shader, static_cast<GLsizei>(Info.size()), nullptr, Info.data());
    LOG(LogCore, Error, "Input overlay shader failed: %s", Info.data());
    glDeleteShader(Shader);
    return 0;
}
}  // namespace

bool FInputDebugOverlay::Initialize() {
    if (Program != 0) return true;
    if (bFailed) return false;
    const char* VertexSource = R"(#version 300 es
layout(location=0) in vec2 Position;
layout(location=1) in vec2 TexCoord;
layout(location=2) in vec3 Color;
uniform vec2 SurfaceSize;
out mediump vec2 UV;
out mediump vec3 Tint;
void main() {
    gl_Position = vec4(Position.x * 2.0 / SurfaceSize.x - 1.0,
                       1.0 - Position.y * 2.0 / SurfaceSize.y, 0.0, 1.0);
    UV = TexCoord;
    Tint = Color;
})";
    const char* FragmentSource = R"(#version 300 es
precision mediump float;
uniform sampler2D Atlas;
in mediump vec2 UV;
in mediump vec3 Tint;
out vec4 OutColor;
void main() {
    if (texture(Atlas, UV).r < 0.5) discard;
    OutColor = vec4(Tint, 1.0);
})";
    const GLuint Vertex = Compile(GL_VERTEX_SHADER, VertexSource);
    const GLuint Fragment = Compile(GL_FRAGMENT_SHADER, FragmentSource);
    if (Vertex != 0 && Fragment != 0) {
        Program = glCreateProgram();
        if (Program != 0) {
            glAttachShader(Program, Vertex);
            glAttachShader(Program, Fragment);
            glLinkProgram(Program);
        }
    }
    if (Vertex != 0) glDeleteShader(Vertex);
    if (Fragment != 0) glDeleteShader(Fragment);
    GLint bLinked = GL_FALSE;
    if (Program != 0) glGetProgramiv(Program, GL_LINK_STATUS, &bLinked);
    if (bLinked != GL_TRUE) {
        std::array<char, 1024> Info{};
        if (Program != 0)
            glGetProgramInfoLog(Program, static_cast<GLsizei>(Info.size()), nullptr, Info.data());
        LOG(LogCore, Error, "Input overlay program failed: %s", Info.data());
        Release();
        bFailed = true;
        return false;
    }
    std::array<std::uint8_t, 256 * 8> Atlas{};
    for (std::size_t I = 0; I < std::size(Glyphs); ++I)
        for (std::size_t Row = 0; Row < 7; ++Row)
            for (std::size_t Col = 0; Col < 5; ++Col)
                if (Glyphs[I][Row] & (1 << (4 - Col))) Atlas[Row * 256 + I * 6 + Col] = 255;
    Atlas[7 * 256 + 255] = 255;  // Solid rectangles sample one white texel.
    glGenTextures(1, &Texture);
    glBindTexture(GL_TEXTURE_2D, Texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, 256, 8, 0, GL_RED, GL_UNSIGNED_BYTE, Atlas.data());
    glGenVertexArrays(1, &VertexArray);
    glGenBuffers(1, &Buffer);
    SizeUniform = glGetUniformLocation(Program, "SurfaceSize");
    Vertices.reserve(MaxVertices);
    if (Texture == 0 || VertexArray == 0 || Buffer == 0 || SizeUniform < 0 ||
        glGetError() != GL_NO_ERROR) {
        LOG(LogCore, Error, "Input overlay resource initialization failed");
        Release();
        bFailed = true;
        return false;
    }
    return true;
}
bool FInputDebugOverlay::Begin(const FPlatformWindow& Window) {
    Vertices.clear();
    Width = Window.Width;
    Height = Window.Height;
    RightEdge = Width - Window.SafeArea.Right;
    SetClip(0, 0, Width, Height);
    return Width > 0 && Height > 0 && Initialize();
}
void FInputDebugOverlay::SetClip(int X, int Y, int W, int H) {
    ClipLeft = static_cast<float>(std::clamp(X, 0, Width));
    ClipTop = static_cast<float>(std::clamp(Y, 0, Height));
    ClipRight = static_cast<float>(std::clamp(X + W, 0, Width));
    ClipBottom = static_cast<float>(std::clamp(Y + H, 0, Height));
}
void FInputDebugOverlay::Quad(float X, float Y, float W, float H, float U0, float V0, float U1,
                              float V1, float R, float G, float B) {
    if (Vertices.size() + 6 > MaxVertices) return;
    if (W <= 0 || H <= 0) return;
    const float L = std::max(X, ClipLeft), T = std::max(Y, ClipTop);
    const float Right = std::min(X + W, ClipRight), Bottom = std::min(Y + H, ClipBottom);
    if (Right <= L || Bottom <= T) return;
    const float OldU = U0, OldV = V0;
    U0 = OldU + (U1 - OldU) * (L - X) / W;
    V0 = OldV + (V1 - OldV) * (T - Y) / H;
    U1 = OldU + (U1 - OldU) * (Right - X) / W;
    V1 = OldV + (V1 - OldV) * (Bottom - Y) / H;
    X = L; Y = T; W = Right - L; H = Bottom - T;
    const FVertex A{X, Y, U0, V0, R, G, B};
    const FVertex C{X + W, Y + H, U1, V1, R, G, B};
    Vertices.insert(Vertices.end(),
                    {A, {X + W, Y, U1, V0, R, G, B}, C, A, C, {X, Y + H, U0, V1, R, G, B}});
}
void FInputDebugOverlay::Rect(int X, int Y, int W, int H, float R, float G, float B) {
    const int Left = std::clamp(X, 0, Width);
    const int Top = std::clamp(Y, 0, Height);
    const int Right = std::clamp(X + W, 0, Width);
    const int Bottom = std::clamp(Y + H, 0, Height);
    constexpr float U = 255.5f / 256;
    constexpr float V = 7.5f / 8;
    if (Right > Left && Bottom > Top)
        Quad(static_cast<float>(Left), static_cast<float>(Top), static_cast<float>(Right - Left),
             static_cast<float>(Bottom - Top), U, V, U, V, R, G, B);
}
void FInputDebugOverlay::Text(const char* String, int X, int Y, int Scale) {
    for (const char* C = String; *C && X + 5 * Scale <= RightEdge; ++C, X += 6 * Scale) {
        int Glyph = -1;
        if (*C >= '0' && *C <= '9') Glyph = *C - '0';
        if (*C >= 'A' && *C <= 'Z') Glyph = 10 + *C - 'A';
        if (*C == '.') Glyph = 36;
        if (*C == '-') Glyph = 37;
        if (*C == ':') Glyph = 38;
        if (Glyph < 0) continue;
        const float U = static_cast<float>(Glyph * 6) / 256;
        Quad(static_cast<float>(X), static_cast<float>(Y), static_cast<float>(5 * Scale),
             static_cast<float>(7 * Scale), U, 0, U + 5.0f / 256, 7.0f / 8, 1, 1, 1);
    }
}
void FInputDebugOverlay::End() {
    if (Vertices.empty()) return;
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glUseProgram(Program);
    glUniform2f(SizeUniform, static_cast<float>(Width), static_cast<float>(Height));
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, Texture);
    glUniform1i(glGetUniformLocation(Program, "Atlas"), 0);
    glBindVertexArray(VertexArray);
    glBindBuffer(GL_ARRAY_BUFFER, Buffer);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(Vertices.size() * sizeof(FVertex)),
                 Vertices.data(), GL_STREAM_DRAW);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(FVertex), nullptr);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(FVertex),
                          reinterpret_cast<const void*>(offsetof(FVertex, U)));
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(FVertex),
                          reinterpret_cast<const void*>(offsetof(FVertex, R)));
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(Vertices.size()));
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glUseProgram(0);
}
void FInputDebugOverlay::Release() {
    if (Buffer != 0) glDeleteBuffers(1, &Buffer);
    if (VertexArray != 0) glDeleteVertexArrays(1, &VertexArray);
    if (Texture != 0) glDeleteTextures(1, &Texture);
    if (Program != 0) glDeleteProgram(Program);
    Buffer = VertexArray = Texture = Program = 0;
    bFailed = false;
    Vertices.clear();
}
