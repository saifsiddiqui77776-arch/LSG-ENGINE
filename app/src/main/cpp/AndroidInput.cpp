#include "AndroidInput.h"

#include <GLES3/gl3.h>
#include <android/input.h>
#include <time.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
// Original 5x7 bitmap alphabet for this temporary diagnostic overlay.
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
    {17, 17, 10, 4, 10, 17, 17},  {17, 17, 10, 4, 4, 4, 4},     {31, 1, 2, 4, 8, 16, 31}};
void Rect(const FPlatformWindow& W, int X, int Y, int Width, int Height, float R, float G,
          float B) {
    const int Left = std::clamp(X, 0, W.Width);
    const int Top = std::clamp(Y, 0, W.Height);
    const int Right = std::clamp(X + Width, 0, W.Width);
    const int Bottom = std::clamp(Y + Height, 0, W.Height);
    glScissor(Left, W.Height - Bottom, std::max(0, Right - Left), std::max(0, Bottom - Top));
    glClearColor(R, G, B, 1);
    glClear(GL_COLOR_BUFFER_BIT);
}
void Text(const FPlatformWindow& W, const char* String, int X, int Y, int Scale) {
    for (const char* C = String; *C && X + 5 * Scale <= W.Width - W.SafeArea.Right;
         ++C, X += 6 * Scale) {
        const std::uint8_t* Glyph = nullptr;
        if (*C >= '0' && *C <= '9') Glyph = Glyphs[*C - '0'];
        if (*C >= 'A' && *C <= 'Z') Glyph = Glyphs[10 + *C - 'A'];
        for (int Row = 0; Row < 7; ++Row) {
            const int Bits = Glyph ? Glyph[Row]
                                   : (*C == '.' && Row == 6
                                          ? 4
                                          : (*C == '-' && Row == 3
                                                 ? 14
                                                 : (*C == ':' && (Row == 2 || Row == 5) ? 4 : 0)));
            for (int Col = 0; Col < 5; ++Col)
                if (Bits & (1 << (4 - Col)))
                    Rect(W, X + Col * Scale, Y + Row * Scale, Scale, Scale, 1, 1, 1);
        }
    }
}
ETouchTool Tool(int Type) {
    switch (Type) {
        case AMOTION_EVENT_TOOL_TYPE_FINGER:
            return ETouchTool::Finger;
        case AMOTION_EVENT_TOOL_TYPE_STYLUS:
            return ETouchTool::Stylus;
        case AMOTION_EVENT_TOOL_TYPE_ERASER:
            return ETouchTool::Eraser;
        default:
            return ETouchTool::Unknown;
    }
}
}  // namespace

double FAndroidInput::Now() {
    timespec Time{};
    clock_gettime(CLOCK_MONOTONIC, &Time);
    return static_cast<double>(Time.tv_sec) + static_cast<double>(Time.tv_nsec) * 1e-9;
}
void FAndroidInput::EnableAxes() {
    GameActivityPointerAxes_enableAxis(AMOTION_EVENT_AXIS_PRESSURE);
    GameActivityPointerAxes_enableAxis(AMOTION_EVENT_AXIS_TILT);
    GameActivityPointerAxes_enableAxis(AMOTION_EVENT_AXIS_ORIENTATION);
}
void FAndroidInput::Record(const FGestureEvents& Events) {
    for (std::size_t I = 0; I < Events.Count; ++I) {
        for (std::size_t J = History.size() - 1; J > 0; --J) History[J] = History[J - 1];
        const auto& E = Events.Items[I];
        ++GestureCount;
        std::snprintf(History[0].data(), History[0].size(), "%s %s DX %.0f DY %.0f S %.2f R %.2f",
                      FGestureRecognizer::Name(E.Type), FGestureRecognizer::PhaseName(E.Phase),
                      E.DeltaX, E.DeltaY, E.Scale, E.Rotation);
    }
}
void FAndroidInput::Cancel(double Time) {
    LastCancelTime = Time;
    Record(Gestures.Cancel(Time));
    Raw.Phase = ETouchPhase::Cancel;
    Raw.Time = Time;
    ActiveTouches = {};
}
void FAndroidInput::Tick() { Record(Gestures.Tick(Now())); }
void FAndroidInput::Process(const GameActivityMotionEvent& E, const FPlatformWindow& W) {
    const double EventTime = static_cast<double>(E.eventTime) * 1e-9;
    if (EventTime < LastCancelTime) return;
    const int Action = E.action & AMOTION_EVENT_ACTION_MASK;
    if (Action == AMOTION_EVENT_ACTION_CANCEL) {
        ++RawCount;
        Cancel(EventTime);
        return;
    }
    if (Action != AMOTION_EVENT_ACTION_DOWN && Action != AMOTION_EVENT_ACTION_POINTER_DOWN &&
        Action != AMOTION_EVENT_ACTION_UP && Action != AMOTION_EVENT_ACTION_POINTER_UP &&
        Action != AMOTION_EVENT_ACTION_MOVE)
        return;
    if (E.pointerCount == 0 || E.pointerCount > MaxTouchPoints) {
        Cancel(EventTime);
        return;
    }
    const std::size_t Index = (E.action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >>
                              AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;
    if (Index >= E.pointerCount) {
        Cancel(EventTime);
        return;
    }
    auto Sample = [&](int HistoryIndex) {
        FTouchFrame Frame;
        Frame.Count = E.pointerCount;
        Frame.Phase = ETouchPhase::Move;
        if (HistoryIndex < 0) {
            if (Action == AMOTION_EVENT_ACTION_DOWN || Action == AMOTION_EVENT_ACTION_POINTER_DOWN)
                Frame.Phase = ETouchPhase::Down;
            if (Action == AMOTION_EVENT_ACTION_UP || Action == AMOTION_EVENT_ACTION_POINTER_UP)
                Frame.Phase = ETouchPhase::Up;
        }
        Frame.ChangedId = E.pointers[Index].id;
        Frame.Time =
            static_cast<double>(HistoryIndex < 0 ? E.eventTime
                                                 : E.historicalEventTimesNanos[HistoryIndex]) *
            1e-9;
        // Old buffered packets must not restore markers after focus/surface loss.
        if (Frame.Time < LastCancelTime) return;
        for (std::size_t I = 0; I < Frame.Count; ++I) {
            const auto& P = E.pointers[I];
            auto Axis = [&](int A) {
                return HistoryIndex < 0 ? GameActivityPointerAxes_getAxisValue(&P, A)
                                        : GameActivityMotionEvent_getHistoricalAxisValue(
                                              &E, A, static_cast<int>(I), HistoryIndex);
            };
            Frame.Points[I] = {P.id,
                               Axis(AMOTION_EVENT_AXIS_X),
                               Axis(AMOTION_EVENT_AXIS_Y),
                               Axis(AMOTION_EVENT_AXIS_PRESSURE),
                               Axis(AMOTION_EVENT_AXIS_TILT),
                               Axis(AMOTION_EVENT_AXIS_ORIENTATION),
                               Tool(P.toolType)};
        }
        Raw = Frame;
        ++RawCount;
        ActiveTouches = Frame;
        if (Frame.Phase == ETouchPhase::Up) {
            ActiveTouches.Count = 0;
            for (std::size_t I = 0; I < Frame.Count; ++I)
                if (Frame.Points[I].Id != Frame.ChangedId)
                    ActiveTouches.Points[ActiveTouches.Count++] = Frame.Points[I];
        }
        for (std::size_t I = 0; I < Frame.Count; ++I) {
            Frame.Points[I].X = W.PixelsToDp(Frame.Points[I].X);
            Frame.Points[I].Y = W.PixelsToDp(Frame.Points[I].Y);
        }
        Record(Gestures.Process(Frame));
    };
    if (Action == AMOTION_EVENT_ACTION_MOVE && E.historicalEventTimesNanos != nullptr)
        for (int H = 0; H < E.historySize; ++H) Sample(H);
    Sample(-1);
}
void FAndroidInput::Draw(const FPlatformWindow& W, int Fps) const {
    const int Scale = std::max(1, static_cast<int>(std::round(1.5f * W.Density)));
    const int Line = 9 * Scale;
    const int X = W.SafeArea.Left + 4 * Scale;
    int Y = W.SafeArea.Top + 4 * Scale;
    glEnable(GL_SCISSOR_TEST);
    // Safe-area border, using original shapes only.
    Rect(W, W.SafeArea.Left, W.SafeArea.Top, W.Width - W.SafeArea.Left - W.SafeArea.Right, 2, 0, 1,
         0.5f);
    Rect(W, W.SafeArea.Left, W.Height - W.SafeArea.Bottom - 2,
         W.Width - W.SafeArea.Left - W.SafeArea.Right, 2, 0, 1, 0.5f);
    Rect(W, W.SafeArea.Left, W.SafeArea.Top, 2, W.Height - W.SafeArea.Top - W.SafeArea.Bottom, 0, 1,
         0.5f);
    Rect(W, W.Width - W.SafeArea.Right - 2, W.SafeArea.Top, 2,
         W.Height - W.SafeArea.Top - W.SafeArea.Bottom, 0, 1, 0.5f);
    char Buffer[192];
    auto Row = [&](const char* S) {
        if (Y + Line <= W.Height - W.SafeArea.Bottom) {
            Rect(W, X - Scale, Y, W.Width - W.SafeArea.Right - X, Line, 0.03f, 0.03f, 0.04f);
            Text(W, S, X, Y, Scale);
            Y += Line;
        }
    };
    std::snprintf(Buffer, sizeof(Buffer), "PHASE 5 A  FPS %d  %d X %d  DPI %.0f", Fps, W.Width,
                  W.Height, W.Density * 160);
    Row(Buffer);
    std::snprintf(Buffer, sizeof(Buffer), "SAFE %d %d %d %d  SURFACE %llu", W.SafeArea.Left,
                  W.SafeArea.Top, W.SafeArea.Right, W.SafeArea.Bottom,
                  static_cast<unsigned long long>(W.SurfaceGeneration));
    Row(Buffer);
    constexpr const char* Phases[] = {"DOWN", "MOVE", "UP", "CANCEL"};
    std::snprintf(Buffer, sizeof(Buffer), "RAW %llu %s ID %d ACTIVE %zu GESTURES %llu",
                  static_cast<unsigned long long>(RawCount),
                  Phases[static_cast<std::size_t>(Raw.Phase)], Raw.ChangedId, ActiveTouches.Count,
                  static_cast<unsigned long long>(GestureCount));
    Row(Buffer);
    // Last raw packet remains visible after lift, including pressure and tilt.
    for (std::size_t I = 0; I < Raw.Count; ++I) {
        const auto& P = Raw.Points[I];
        std::snprintf(Buffer, sizeof(Buffer), "ID %d X %.0f Y %.0f P %.2f T %.2f O %.2f TOOL %d",
                      P.Id, P.X, P.Y, P.Pressure, P.Tilt, P.Orientation, static_cast<int>(P.Tool));
        Row(Buffer);
    }
    for (const auto& Entry : History)
        if (Entry[0]) Row(Entry.data());
    // Draw markers after text so touches remain visible anywhere on the surface.
    for (std::size_t I = 0; I < ActiveTouches.Count; ++I) {
        const auto& P = ActiveTouches.Points[I];
        if (!std::isfinite(P.X) || !std::isfinite(P.Y)) continue;
        const int Px = static_cast<int>(std::clamp(P.X, 0.0f, static_cast<float>(W.Width)));
        const int Py = static_cast<int>(std::clamp(P.Y, 0.0f, static_cast<float>(W.Height)));
        const int Radius = 6 * Scale;
        Rect(W, Px - Radius, Py - Scale, Radius * 2, Scale * 2, 1, 0.7f, 0);
        Rect(W, Px - Scale, Py - Radius, Scale * 2, Radius * 2, 1, 0.7f, 0);
        std::snprintf(Buffer, sizeof(Buffer), "%d", P.Id);
        Text(W, Buffer, Px + Radius, Py, Scale);
    }
    glDisable(GL_SCISSOR_TEST);
}
