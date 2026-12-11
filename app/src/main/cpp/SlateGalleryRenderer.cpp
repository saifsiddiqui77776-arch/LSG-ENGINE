#include "SlateGalleryRenderer.h"

#include <android/input.h>
#include <jni.h>

#include <cctype>
#include <cstdio>
#include <mutex>

using namespace LSG::Slate;
namespace {
std::mutex SnapshotMutex;
std::string Snapshot = "{}";
EKey Key(int Code) {
    switch (Code) {
        case 61: return EKey::Tab;
        case 66: return EKey::Enter;
        case 62: return EKey::Space;
        case 111: return EKey::Escape;
        case 21: return EKey::Left;
        case 22: return EKey::Right;
        case 19: return EKey::Up;
        case 20: return EKey::Down;
        case 122: return EKey::Home;
        case 123: return EKey::End;
        case 67: return EKey::Backspace;
        case 112: return EKey::Delete;
        default: return EKey::None;
    }
}
}
extern "C" JNIEXPORT jstring JNICALL Java_com_lsg_engine_MainActivity_nativeGallerySnapshot(JNIEnv* Env, jobject) {
    std::lock_guard Lock(SnapshotMutex); return Env->NewStringUTF(Snapshot.c_str());
}
void FSlateGalleryRenderer::Draw(const FPlatformWindow& W, int Fps, FInputDebugOverlay& Overlay) {
    const auto Start = std::chrono::steady_clock::now();
    const double Delta = std::chrono::duration<double>(Start - LastFrame).count(); LastFrame = Start;
    Scale = std::max(1.0f, W.Density); Left = static_cast<float>(W.SafeArea.Left); Top = static_cast<float>(W.SafeArea.Top) + 44 * Scale;
    Gallery.Frame({std::max(0.0f, (static_cast<float>(W.Width - W.SafeArea.Right) - Left) / Scale),
                   std::max(0.0f, (static_cast<float>(W.Height - W.SafeArea.Bottom) - Top) / Scale)}, Delta, DrawList);
    if (!Overlay.Begin(W)) return;
    for (const auto& E : DrawList) {
        Overlay.SetClip(static_cast<int>(Left + E.Clip.X * Scale), static_cast<int>(Top + E.Clip.Y * Scale),
                        static_cast<int>(E.Clip.W * Scale), static_cast<int>(E.Clip.H * Scale));
        const int X = static_cast<int>(Left + E.Bounds.X * Scale), Y = static_cast<int>(Top + E.Bounds.Y * Scale);
        const int Width = static_cast<int>(E.Bounds.W * Scale), Height = static_cast<int>(E.Bounds.H * Scale);
        if (E.Type == EDrawType::Text) {
            std::string Text = E.Text; for (auto& C : Text) C = static_cast<char>(std::toupper(static_cast<unsigned char>(C)));
            Overlay.Text(Text.c_str(), X + 2, Y + 4, std::max(1, static_cast<int>(Scale)));
        } else if (E.Type == EDrawType::Image) {
            // Original built-in checker image, presented by the Phase 8 debug adapter.
            for (int R = 0; R < 4; ++R) for (int C = 0; C < 4; ++C) {
                const float V = (R + C) % 2 ? 0.8f : 0.2f;
                Overlay.Rect(X + C * Width / 4, Y + R * Height / 4, Width / 4, Height / 4, V, V * 0.8f, 0.6f);
            }
        } else Overlay.Rect(X, Y, Width, Height, E.Color.R, E.Color.G, E.Color.B);
    }
    Overlay.End();
    const auto Tree = Gallery.GetTree();
    const auto B = Tree->GetGeometry().Bounds;
    const double CpuMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Start).count();
    char Buffer[512];
    std::snprintf(Buffer, sizeof(Buffer), "{\"fps\":%d,\"rows\":%zu,\"live\":%zu,\"created\":%zu,\"first\":%zu,\"offset\":%.2f,\"cpuMs\":%.3f,\"treeX\":%.1f,\"treeY\":%.1f,\"treeW\":%.1f,\"treeH\":%.1f,\"clicks\":%zu}",
                  Fps, Tree->GetItemCount(), Tree->GetLiveRowCount(), Tree->GetCreatedRowCount(), Tree->GetFirstVisibleIndex(),
                  static_cast<double>(Tree->GetScrollOffset()), CpuMs, static_cast<double>(Left + B.X * Scale),
                  static_cast<double>(Top + B.Y * Scale), static_cast<double>(B.W * Scale), static_cast<double>(B.H * Scale), Gallery.GetClickCount());
    std::lock_guard Lock(SnapshotMutex); Snapshot = Buffer;
}
void FSlateGalleryRenderer::Motion(const GameActivityMotionEvent& E, const FPlatformWindow&) {
    const int Action = E.action & AMOTION_EVENT_ACTION_MASK;
    if (Action == AMOTION_EVENT_ACTION_CANCEL) { Cancel(); ActivePointer = -1; return; }
    if (E.pointerCount == 0) return;
    if (Action == AMOTION_EVENT_ACTION_DOWN) ActivePointer = E.pointers[0].id;
    std::size_t Index = E.pointerCount;
    for (std::size_t I = 0; I < E.pointerCount; ++I) if (E.pointers[I].id == ActivePointer) { Index = I; break; }
    if (Index == E.pointerCount) return;
    FUIEvent Event;
    if (Action == AMOTION_EVENT_ACTION_DOWN) Event.Type = EEventType::PointerDown;
    else if (Action == AMOTION_EVENT_ACTION_MOVE) Event.Type = EEventType::PointerMove;
    else if (Action == AMOTION_EVENT_ACTION_UP) { Event.Type = EEventType::PointerUp; ActivePointer = -1; }
    else return;
    Event.Position = {(GameActivityPointerAxes_getX(&E.pointers[Index]) - Left) / Scale,
                      (GameActivityPointerAxes_getY(&E.pointers[Index]) - Top) / Scale};
    Gallery.GetApplication().RouteEvent(std::move(Event));
}
void FSlateGalleryRenderer::Device(const FDeviceEvent& E) {
    FUIEvent Event;
    if (E.Kind == EInputKind::Key) {
        Event.Type = E.Value > 0 ? EEventType::KeyDown : EEventType::KeyUp; Event.Key = Key(E.Code);
        const int Meta = static_cast<int>(E.X); Event.bShift = (Meta & 1) != 0; Event.bAlt = (Meta & 2) != 0; Event.bControl = (Meta & 0x1000) != 0;
        if (Event.Key == EKey::None) return;
    } else if (E.Kind == EInputKind::Scroll) { Event.Type = EEventType::Wheel; Event.WheelDelta = E.Value; Event.Position = {(E.X - Left) / Scale, (E.Y - Top) / Scale}; }
    else if (E.Kind == EInputKind::Back) { Event.Type = EEventType::KeyDown; Event.Key = EKey::Escape; }
    else return;
    Gallery.GetApplication().RouteEvent(std::move(Event));
}
