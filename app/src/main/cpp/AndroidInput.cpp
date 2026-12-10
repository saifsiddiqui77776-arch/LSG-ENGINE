#include "AndroidInput.h"

#include <android/input.h>
#include <android/log.h>
#include <time.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>

#include "AndroidMotionTime.h"
#include "DebugInputProbe.h"
#include "InputDiagnosticLayout.h"

namespace {
#if defined(LSG_INPUT_DEVICE_TESTS)
void Diag(const char* Format, ...) {
    va_list Args;
    va_start(Args, Format);
    __android_log_vprint(ANDROID_LOG_INFO, "LSGInputDiag", Format, Args);
    va_end(Args);
}
#endif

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

FAndroidInput::FAndroidInput() {
    Mapping.SetContexts({{"Editor",
                          10,
                          true,
                          {{"MOVE X", EInputKind::Key, 29, -1, 0},
                           {"MOVE X", EInputKind::Key, 32, 1, 0},
                           {"MOVE X", EInputKind::Axis, 0, 1, 0.15f},
                           {"ACCEPT", EInputKind::Key, 66, 1, 0},
                           {"ACCEPT", EInputKind::Button, 96, 1, 0},
                           {"SELECT", EInputKind::Button, 1, 1, 0}}}});
}

void FAndroidInput::ProcessDevice(const FDeviceEvent& E) {
    if (E.Kind == EInputKind::Device && E.Code == 4) {
        EditorBottom = std::isfinite(E.Value) ? static_cast<int>(E.Value) : 0;
        return;
    }
    ++PlatformEventCount;
#if defined(LSG_INPUT_DEVICE_TESTS)
    RecordDebugDevice(E);
#endif
    if (E.Kind == EInputKind::Memory) MemoryLevel = E.Code;
    if (E.Kind == EInputKind::Thermal) ThermalLevel = E.Code;
    if (E.Kind == EInputKind::Device && E.Code <= 0) Mapping.Cancel(E.Code < 0 ? -1 : E.Device);
    for (std::size_t I = DeviceHistory.size() - 1; I > 0; --I)
        DeviceHistory[I] = DeviceHistory[I - 1];
    constexpr const char* Kinds[] = {"KEY",  "BUTTON", "AXIS",   "POINTER", "SCROLL", "HOVER",
                                     "TEXT", "BACK",   "MEMORY", "THERMAL", "DEVICE"};
    std::snprintf(DeviceHistory[0].data(), DeviceHistory[0].size(),
                  "%s D%d C%d V%.2f XY%.0f,%.0f %.48s", Kinds[static_cast<int>(E.Kind)], E.Device,
                  E.Code, E.Value, E.X, E.Y, E.Text.c_str());
    if (E.Kind == EInputKind::Text)
        std::snprintf(DeviceHistory[0].data(), DeviceHistory[0].size(),
                      "TEXT BYTES %zu SEL %d:%d COMPOSE %d:%d %.40s", E.Text.size(),
                      E.SelectionStart, E.SelectionEnd, E.CompositionStart, E.CompositionEnd,
                      E.Text.c_str());
    Mapping.Process(E);
}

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
#if defined(LSG_INPUT_DEVICE_TESTS)
        Diag("gesture type=%zu phase=%zu pointers=%d time=%.3f", static_cast<std::size_t>(E.Type),
             static_cast<std::size_t>(E.Phase), E.PointerCount, E.Time);
        RecordDebugGesture(E);
#endif
        ++GestureCount;
        std::snprintf(History[0].data(), History[0].size(), "%s %s DX %.0f DY %.0f S %.2f R %.2f",
                      FGestureRecognizer::Name(E.Type), FGestureRecognizer::PhaseName(E.Phase),
                      E.DeltaX, E.DeltaY, E.Scale, E.Rotation);
    }
}
void FAndroidInput::Cancel(double Time) {
    Mapping.Cancel();
    LastCancelTime = Time;
    Record(Gestures.Cancel(Time));
    Raw.Phase = ETouchPhase::Cancel;
    Raw.Time = Time;
    ActiveTouches = {};
}
void FAndroidInput::Tick() { Record(Gestures.Tick(Now())); }
void FAndroidInput::Process(const GameActivityMotionEvent& E, const FPlatformWindow& W) {
    ++PacketCount;
    const double EventTime = FAndroidMotionTime::CurrentSeconds(E.eventTime);
#if defined(LSG_INPUT_DEVICE_TESTS)
    static int DiagProcess = 0;
    if (DiagProcess < 600) {
        ++DiagProcess;
        Diag("motion action=%d pointers=%d rawTime=%lld seconds=%.3f cancel=%.3f stale=%d",
             E.action, E.pointerCount, static_cast<long long>(E.eventTime), EventTime,
             LastCancelTime, EventTime < LastCancelTime ? 1 : 0);
    }
#endif
    if (EventTime < LastCancelTime) {
        ++StaleCount;
        return;
    }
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
            HistoryIndex < 0
                ? EventTime
                : FAndroidMotionTime::HistoricalSeconds(E.historicalEventTimesNanos[HistoryIndex]);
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
void FAndroidInput::Draw(const FPlatformWindow& W, int Fps, FInputDebugOverlay& Overlay) const {
    if (!Overlay.Begin(W)) return;
    const FInputDiagnosticLayout Layout(W, EditorBottom);
    const int Scale = Layout.Scale;
    const int Line = Layout.Line;
    const int X = W.SafeArea.Left + 4 * Scale;
    int Y = Layout.HeaderTop;
    auto Rect = [&](const FPlatformWindow&, int Rx, int Ry, int Rw, int Rh, float R, float G,
                    float B) { Overlay.Rect(Rx, Ry, Rw, Rh, R, G, B); };
    auto Text = [&](const FPlatformWindow&, const char* String, int Tx, int Ty, int Size) {
        Overlay.Text(String, Tx, Ty, Size);
    };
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
        if (Layout.FitsRow(Y)) {
            Rect(W, X - Scale, Y, W.Width - W.SafeArea.Right - X, Line, 0.03f, 0.03f, 0.04f);
            Text(W, S, X, Y, Scale);
            Y += Line;
        }
    };
    std::snprintf(Buffer, sizeof(Buffer), "PHASE 5  FPS %d  %d X %d  DPI %.0f", Fps, W.Width,
                  W.Height, W.Density * 160);
    Row(Buffer);
    Y = Layout.BodyTop;
    std::snprintf(Buffer, sizeof(Buffer),
                  "PLATFORM EVENTS %llu MEMORY %d THERMAL %d MOVE %.2f ACCEPT %.0f",
                  static_cast<unsigned long long>(PlatformEventCount), MemoryLevel, ThermalLevel,
                  Mapping.Value("MOVE X"), Mapping.Value("ACCEPT"));
    Row(Buffer);
    for (const auto& Entry : DeviceHistory)
        if (Entry[0]) Row(Entry.data());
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
    std::snprintf(Buffer, sizeof(Buffer), "PACKETS %llu STALE %llu DRAW 1",
                  static_cast<unsigned long long>(PacketCount),
                  static_cast<unsigned long long>(StaleCount));
    Row(Buffer);
    if (RawCount == 0) Row("TOUCH SCREEN - MARKERS AND GESTURES APPEAR");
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
        const int Radius = 12 * Scale;
        Rect(W, Px - Radius, Py - Scale, Radius * 2, Scale * 2, 1, 0.7f, 0);
        Rect(W, Px - Scale, Py - Radius, Scale * 2, Radius * 2, 1, 0.7f, 0);
        std::snprintf(Buffer, sizeof(Buffer), "%d", P.Id);
        Text(W, Buffer, Px + Radius, Py, Scale);
    }
    // A short tap can begin/end between frames: leave a visible release marker.
    if (ActiveTouches.Count == 0 && Raw.Count > 0 && Raw.Phase == ETouchPhase::Up &&
        Now() - Raw.Time < 0.75) {
        const auto& P = Raw.Points[0];
        if (std::isfinite(P.X) && std::isfinite(P.Y)) {
            const int Px = static_cast<int>(std::clamp(P.X, 0.0f, static_cast<float>(W.Width)));
            const int Py = static_cast<int>(std::clamp(P.Y, 0.0f, static_cast<float>(W.Height)));
            const int Radius = 12 * Scale;
            Rect(W, Px - Radius, Py - Radius, 2 * Radius, Scale, 1, 0.7f, 0);
            Rect(W, Px - Radius, Py + Radius, 2 * Radius, Scale, 1, 0.7f, 0);
            Rect(W, Px - Radius, Py - Radius, Scale, 2 * Radius, 1, 0.7f, 0);
            Rect(W, Px + Radius, Py - Radius, Scale, 2 * Radius, 1, 0.7f, 0);
        }
    }
    const int FooterY = Layout.FooterTop;
    const int Cell = (W.Width - W.SafeArea.Left - W.SafeArea.Right) / 4;
    constexpr const char* Labels[] = {"IME / F2", "COPY", "PASTE", "HAPTIC"};
    for (int I = 0; I < 4; ++I) {
        Overlay.Rect(W.SafeArea.Left + I * Cell, FooterY, Cell - 2,
                     static_cast<int>(40 * W.Density), 0.05f, 0.15f, 0.25f);
        Overlay.Text(Labels[I], W.SafeArea.Left + I * Cell + Scale, FooterY + Scale, Scale);
    }
    Overlay.End();
}
