#include "SlateGalleryRenderer.h"

#include <android/input.h>
#include <jni.h>
#include <android/asset_manager.h>
#include "GlesRHI.h"
#include "SlateStyle.h"

#include <cctype>
#include <cstdio>
#include <mutex>
#include <atomic>

using namespace LSG::Slate;
namespace {
std::mutex SnapshotMutex;
std::string Snapshot = "{}";
std::atomic<unsigned> NextWorkspaceGeneration{0};
EKey Key(int Code) {
    if (Code >= 29 && Code <= 54) return static_cast<EKey>(static_cast<int>(EKey::A) + Code - 29);
    switch (Code) {
        case 131: return EKey::F1;
        case 132: return EKey::F2;
        case 135: return EKey::F5;
        case 139: return EKey::F9;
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
std::size_t Utf16Offset(const std::string& Text, int Offset) {
    if (Offset <= 0) return 0;
    std::size_t I = 0; int Units = 0;
    while (I < Text.size() && Units < Offset) {
        const auto C = static_cast<unsigned char>(Text[I]);
        const std::size_t Bytes = C < 0x80 ? 1 : C < 0xe0 ? 2 : C < 0xf0 ? 3 : 4;
        Units += Bytes == 4 ? 2 : 1; I = std::min(Text.size(), I + Bytes);
    }
    return I;
}
}
extern "C" JNIEXPORT jstring JNICALL Java_com_lsg_engine_MainActivity_nativeGallerySnapshot(JNIEnv* Env, jobject) {
    std::lock_guard Lock(SnapshotMutex); return Env->NewStringUTF(Snapshot.c_str());
}
FSlateGalleryRenderer::FSlateGalleryRenderer() {
    std::lock_guard Lock(SnapshotMutex); Snapshot = "{}";
}
void FSlateGalleryRenderer::Release() {
    if (Device) Device->WaitIdle();
    for (auto& Frame : Frames) { Frame.Renderer.reset(); Frame.Commands.reset(); Frame.Fence.reset(); }
    NextFrame = 0; Target.reset(); Swapchain.reset(); Device.reset();
}
void FSlateGalleryRenderer::EnableDocking(const std::string& Directory) {
    WorkspaceGeneration = ++NextWorkspaceGeneration;
    Docking = std::make_unique<FDockingDemo>();
    if (!Directory.empty()) Docking->SetStoragePath(Directory + "/EditorLayout.json");
}
void FSlateGalleryRenderer::EnableEditor(const std::string& Directory) {
    WorkspaceGeneration = ++NextWorkspaceGeneration;
    Editor = std::make_unique<LSG::Editor::FEditorShell>();
    Editor->SetStoragePath(Directory);
}
void FSlateGalleryRenderer::Draw(const FPlatformWindow& W, int Fps, FInputDebugOverlay& Overlay, android_app* App) {
    (void)Overlay;
    if (!bFontsLoaded) {
        for (const auto* Name : {"Inter", "NotoSansSC", "NotoSansArabic", "NotoSansDevanagari"}) {
            const auto Path = std::string("Fonts/") + Name + ".ttf";
            auto* Asset = AAssetManager_open(App->activity->assetManager, Path.c_str(), AASSET_MODE_BUFFER);
            if (!Asset) continue;
            const auto Length = AAsset_getLength64(Asset);
            if (Length > 0 && Length <= 32 * 1024 * 1024) {
                std::vector<std::uint8_t> Bytes(static_cast<std::size_t>(Length));
                if (AAsset_read(Asset, Bytes.data(), Bytes.size()) == Length) Text.AddFont(std::move(Bytes));
            }
            AAsset_close(Asset);
        }
        bFontsLoaded = true;
    }
    FSlateText::Set(&Text);
    const auto Start = std::chrono::steady_clock::now();
    const double Delta = std::chrono::duration<double>(Start - LastFrame).count(); LastFrame = Start;
    Scale = std::max(1.0f, W.Density) * FSlateStyleSet::Get().GetScale(); Left = static_cast<float>(W.SafeArea.Left); Top = static_cast<float>(W.SafeArea.Top) + 44 * Scale;
    const LSG::Slate::FVector2 Size{std::max(0.0f, (static_cast<float>(W.Width - W.SafeArea.Right) - Left) / Scale),
                   std::max(0.0f, (static_cast<float>(W.Height - W.SafeArea.Bottom) - Top) / Scale)};
    if (Editor) Editor->Frame(Size, Delta, DrawList); else if (Docking) Docking->Frame(Size, Delta, DrawList); else Gallery.Frame(Size, Delta, DrawList);
    const auto Focus = Application().GetFocus();
    if (Focus && Focus->SupportsTextInput() && (bRequestText || EditingWidget.lock() != Focus)) {
        JNIEnv* Env = nullptr;
        if (App->activity->vm->AttachCurrentThread(&Env, nullptr) == JNI_OK) {
            const auto Class = Env->GetObjectClass(App->activity->javaGameActivity);
            const auto Method = Env->GetMethodID(Class, "beginSlateTextInput", "([B)V");
            const auto Text = Focus->GetEditableText();
            const auto Bytes = Env->NewByteArray(static_cast<jsize>(Text.size()));
            if (Bytes) Env->SetByteArrayRegion(Bytes, 0, static_cast<jsize>(Text.size()), reinterpret_cast<const jbyte*>(Text.data()));
            if (Method && Bytes) Env->CallVoidMethod(App->activity->javaGameActivity, Method, Bytes);
            if (Env->ExceptionCheck()) Env->ExceptionClear();
            if (Bytes) Env->DeleteLocalRef(Bytes);
            Env->DeleteLocalRef(Class); App->activity->vm->DetachCurrentThread();
        }
        EditingWidget = Focus;
    }
    bRequestText = false;
    const auto LayoutEnd = std::chrono::steady_clock::now();
    if (!Device) {
        Device = CreateGlesRHIDevice();
        if (!Device) return;
        FRHISwapchainDesc Desc; Desc.Width = W.Width; Desc.Height = W.Height;
        Swapchain = Device->CreateSwapchain(Desc);
        if (!Swapchain) { Release(); return; }
        for (auto& Frame : Frames) {
            Frame.Commands = Device->CreateCommandList(); Frame.Fence = Device->CreateFence(true);
            Frame.Renderer = std::make_unique<FSlateRenderer>();
            if (!Frame.Commands || !Frame.Fence || !Frame.Renderer->Initialize(*Device, Swapchain->GetFormat())) { Release(); return; }
        }
    }
    // Each slot owns its mutable instances, atlas uploads, descriptors and stencil.
    // Wait only when reusing that slot, allowing CPU work to overlap the prior GPU frame.
    auto& Frame = Frames[NextFrame];
    auto& Commands = Frame.Commands; auto& Fence = Frame.Fence; auto& Renderer = Frame.Renderer;
    if (!Fence->Wait()) { Release(); return; }
    const auto WaitEnd = std::chrono::steady_clock::now();
    if (Swapchain->GetWidth() != static_cast<unsigned>(W.Width) || Swapchain->GetHeight() != static_cast<unsigned>(W.Height)) {
        if (!Swapchain->Resize(W.Width, W.Height)) { Release(); return; }
    }
    unsigned Image = 0;
    if (Swapchain->AcquireNextImage(Image) != ERHISwapchainStatus::Ok || !Commands->Begin()) { Release(); return; }
    FSlateBatcher Batcher; const auto Batches = Batcher.Build(DrawList, Text, Scale, {Left, Top});
    const auto BatchEnd = std::chrono::steady_clock::now();
    if (!Renderer->Prepare(*Device, *Commands, Batches, Text)) { Release(); return; }
    auto* ImageTarget = Swapchain->GetImage(Image);
    FRHIBarrier Barrier{ImageTarget, nullptr, EResourceState::Undefined, EResourceState::ColorAttachment}; Commands->ResourceBarrier(&Barrier, 1);
    Renderer->Draw(*Commands, ImageTarget, Batches);
    Barrier.Before = EResourceState::ColorAttachment; Barrier.After = EResourceState::Present; Commands->ResourceBarrier(&Barrier, 1);
    Fence->Reset();
    if (!Commands->End() || !Device->Submit(Commands.get(), Fence.get())) { Release(); return; }
    const auto SubmitEnd = std::chrono::steady_clock::now();
    if (Swapchain->Present(Image) != ERHISwapchainStatus::Ok) { Release(); return; }
    NextFrame = (NextFrame + 1) % Frames.size();
    const auto PresentEnd = std::chrono::steady_clock::now();
    const auto Tree = Gallery.GetTree();
    const auto B = Tree->GetGeometry().Bounds;
    const auto Language = Gallery.GetLanguageBounds();
    const auto DensityButton = Gallery.GetDensityButtonBounds(), ScaleButton = Gallery.GetScaleButtonBounds();
    const double CpuMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Start).count();
    const auto Milliseconds = [](auto Begin, auto End) { return std::chrono::duration<double, std::milli>(End - Begin).count(); };
    char Buffer[1280];
    std::snprintf(Buffer, sizeof(Buffer), "{\"fps\":%d,\"rows\":%zu,\"live\":%zu,\"created\":%zu,\"first\":%zu,\"offset\":%.2f,\"cpuMs\":%.3f,\"treeX\":%.1f,\"treeY\":%.1f,\"treeW\":%.1f,\"treeH\":%.1f,\"clicks\":%zu,\"frame\":%llu,\"fonts\":%zu,\"pages\":%zu,\"quads\":%zu,\"batches\":%zu,\"errors\":%u,\"scale\":%.2f,\"touch\":%d,\"languageX\":%.1f,\"languageY\":%.1f,\"languageLine\":%.1f,\"uiScale\":%.2f,\"densityX\":%.1f,\"densityY\":%.1f,\"scaleX\":%.1f,\"scaleY\":%.1f,\"layoutMs\":%.3f,\"waitMs\":%.3f,\"batchMs\":%.3f,\"submitMs\":%.3f,\"presentMs\":%.3f}",
                  Fps, Tree->GetItemCount(), Tree->GetLiveRowCount(), Tree->GetCreatedRowCount(), Tree->GetFirstVisibleIndex(),
                  static_cast<double>(Tree->GetScrollOffset()), CpuMs, static_cast<double>(Left + B.X * Scale),
                  static_cast<double>(Top + B.Y * Scale), static_cast<double>(B.W * Scale), static_cast<double>(B.H * Scale), Gallery.GetClickCount(), static_cast<unsigned long long>(++FrameNumber),
                  Text.GetFontCount(), Text.GetPages().size(), Batches.Instances.size(), Batches.Batches.size(), Device->GetValidationErrorCount(), static_cast<double>(Scale),
                  FSlateStyleSet::Get().GetDensity() == ESlateDensity::Touch ? 1 : 0, static_cast<double>(Left + Language.X * Scale), static_cast<double>(Top + Language.Y * Scale), static_cast<double>(Language.H * Scale / 4),
                  static_cast<double>(FSlateStyleSet::Get().GetScale()),
                  static_cast<double>(Left + (DensityButton.X + DensityButton.W / 2) * Scale), static_cast<double>(Top + (DensityButton.Y + DensityButton.H / 2) * Scale),
                  static_cast<double>(Left + (ScaleButton.X + ScaleButton.W / 2) * Scale), static_cast<double>(Top + (ScaleButton.Y + ScaleButton.H / 2) * Scale),
                  Milliseconds(Start, LayoutEnd), Milliseconds(LayoutEnd, WaitEnd), Milliseconds(WaitEnd, BatchEnd), Milliseconds(BatchEnd, SubmitEnd), Milliseconds(SubmitEnd, PresentEnd));
    std::string Published = Buffer;
    if (Docking) {
        const auto Workspace = Docking->GetWorkspace();
        Published = "{\"docking\":true,\"workspace\":" + std::to_string(WorkspaceGeneration) + ",\"frame\":" + std::to_string(FrameNumber) + ",\"errors\":" + std::to_string(Device->GetValidationErrorCount()) +
            ",\"fps\":" + std::to_string(Fps) + ",\"modal\":" + (Workspace->IsModalOpen() ? "true" : "false") + ",\"layout\":" + Docking->GetManager()->SaveJson() + ",\"rects\":{";
        bool bFirst = true;
        for (const auto* Id : {"Viewport", "Outliner", "Details", "ContentDrawer", "LayoutHelp"}) {
            if (!bFirst) Published += ",";
            bFirst = false; const auto Bounds = Workspace->GetTabBounds(Id), Content = Workspace->GetContentBounds(Id);
            Published += "\"" + std::string(Id) + "\":[" + std::to_string(Left + Bounds.X * Scale) + "," + std::to_string(Top + Bounds.Y * Scale) + "," +
                std::to_string(Bounds.W * Scale) + "," + std::to_string(Bounds.H * Scale) + "," + std::to_string(Left + Content.X * Scale) + "," +
                std::to_string(Top + Content.Y * Scale) + "," + std::to_string(Content.W * Scale) + "," + std::to_string(Content.H * Scale) + "]";
        }
        const auto Menu = Workspace->GetWindowMenuBounds();
        Published += "},\"windowX\":" + std::to_string(Left + (Menu.X + Menu.W / 2) * Scale) + ",\"windowY\":" + std::to_string(Top + (Menu.Y + Menu.H / 2) * Scale) + "}";
    }
    if (Editor) {
        Published = "{\"editor\":true,\"workspace\":" + std::to_string(WorkspaceGeneration) + ",\"frame\":" + std::to_string(FrameNumber) +
            ",\"errors\":" + std::to_string(Device->GetValidationErrorCount()) + ",\"testValue\":" + std::to_string(Editor->GetTestValue()) +
            ",\"dirty\":" + (Editor->GetTransactions().IsDirty() ? "true" : "false") + ",\"history\":" + std::to_string(Editor->GetConsole().GetHistory().size()) +
            ",\"consoleLines\":" + std::to_string(LSG::Editor::FEditorLog::Get().Filter("", "Cmd").size()) +
            ",\"modal\":" + (Editor->GetWorkspace()->IsModalOpen() ? "true" : "false") + ",\"controls\":{";
        bool bFirst = true;
        for (const auto* Id : {"Increment","Decrement","Undo","Redo","Save","Console","TestProperty","Menu.File","Menu.Edit","Menu.Window","Menu.Compact","ContentDrawer","Mode","Cmd","Run"}) {
            if (!bFirst) Published += ",";
            bFirst = false; const auto B = Editor->GetControlBounds(Id);
            Published += "\"" + std::string(Id) + "\":[" + std::to_string(Left+B.X*Scale) + "," + std::to_string(Top+B.Y*Scale) + "," + std::to_string(B.W*Scale) + "," + std::to_string(B.H*Scale) + "]";
        }
        Published += "}}";
    }
    std::lock_guard Lock(SnapshotMutex); Snapshot = std::move(Published);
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
    else if (Action == AMOTION_EVENT_ACTION_UP) { Event.Type = EEventType::PointerUp; ActivePointer = -1; bRequestText = true; }
    else return;
    Event.Position = {(GameActivityPointerAxes_getX(&E.pointers[Index]) - Left) / Scale,
                      (GameActivityPointerAxes_getY(&E.pointers[Index]) - Top) / Scale};
    Event.bSecondary = (E.buttonState & AMOTION_EVENT_BUTTON_SECONDARY) != 0;
    Application().RouteEvent(std::move(Event));
}
void FSlateGalleryRenderer::OnDevice(const FDeviceEvent& E) {
    FUIEvent Event;
    if (E.Kind == EInputKind::Text && E.Code == 0) {
        Event.Type = EEventType::Text; Event.Text = E.Text; Event.bTextSnapshot = true;
        Event.SelectionStart = Utf16Offset(E.Text, E.SelectionStart); Event.SelectionEnd = Utf16Offset(E.Text, E.SelectionEnd);
        Event.CompositionStart = E.CompositionStart < 0 ? -1 : static_cast<int>(Utf16Offset(E.Text, E.CompositionStart));
        Event.CompositionEnd = E.CompositionEnd < 0 ? -1 : static_cast<int>(Utf16Offset(E.Text, E.CompositionEnd));
    } else if (E.Kind == EInputKind::Key) {
        Event.Type = E.Value > 0 ? EEventType::KeyDown : EEventType::KeyUp; Event.Key = Key(E.Code);
        const int Meta = static_cast<int>(E.X); Event.bShift = (Meta & 1) != 0; Event.bAlt = (Meta & 2) != 0; Event.bControl = (Meta & 0x1000) != 0;
        if (Event.Key == EKey::None) return;
    } else if (E.Kind == EInputKind::Scroll && E.Code == AMOTION_EVENT_AXIS_VSCROLL) { Event.Type = EEventType::Wheel; Event.WheelDelta = E.Value; Event.Position = {(E.X - Left) / Scale, (E.Y - Top) / Scale}; }
    else if (E.Kind == EInputKind::Hover) {
        if (E.Code == AMOTION_EVENT_ACTION_HOVER_EXIT) { Application().CancelInput(); return; }
        Event.Type = EEventType::PointerMove; Event.Position = {(E.X - Left) / Scale, (E.Y - Top) / Scale};
    }
    else if (E.Kind == EInputKind::Pointer) {
        Event.Position = {(E.X - Left) / Scale, (E.Y - Top) / Scale};
        Event.bSecondary = (static_cast<int>(E.Value) & AMOTION_EVENT_BUTTON_SECONDARY) != 0;
        if (E.Code == AMOTION_EVENT_ACTION_DOWN) Event.Type = EEventType::PointerDown;
        else if (E.Code == AMOTION_EVENT_ACTION_UP) Event.Type = EEventType::PointerUp;
        else if (E.Code == AMOTION_EVENT_ACTION_MOVE) Event.Type = EEventType::PointerMove;
        else if (E.Code == AMOTION_EVENT_ACTION_CANCEL) { Cancel(); return; }
        else return;
    }
    else if (E.Kind == EInputKind::Back) { Event.Type = EEventType::KeyDown; Event.Key = EKey::Escape; }
    else return;
    Application().RouteEvent(std::move(Event));
}
