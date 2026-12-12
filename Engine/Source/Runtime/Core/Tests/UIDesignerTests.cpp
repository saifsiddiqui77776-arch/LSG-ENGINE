#include <gtest/gtest.h>

#include <limits>
#include <set>

#include "Files/PlatformFile.h"
#include "UIDesigner.h"

using namespace LSG::Slate;
using namespace LSG::GameUI;
using namespace LSG::UIDesigner;
namespace {
FUIEvent Pointer(EEventType Type, float X, float Y) {
    FUIEvent E;
    E.Type = Type;
    E.Position = {X, Y};
    return E;
}
void Click(FSlateApplication& App, FRect B) {
    App.RouteEvent(Pointer(EEventType::PointerDown, B.X + B.W / 2, B.Y + B.H / 2));
    App.RouteEvent(Pointer(EEventType::PointerUp, B.X + B.W / 2, B.Y + B.H / 2));
}
FWidget FindButton(FWidget Root, const std::string& Text) {
    if (Root->GetTypeName() == "SButton") {
        auto B = std::static_pointer_cast<SButton>(Root);
        if (auto C = B->GetContent(); C && C->GetTypeName() == "STextBlock" &&
                                      std::static_pointer_cast<STextBlock>(C)->GetText() == Text)
            return B;
    }
    for (auto C : Root->GetChildren())
        if (auto W = FindButton(C, Text)) return W;
    return {};
}
std::string TempPath() {
    return std::string(*FPlatformFile::CombinePaths(FPlatformFile::GetTempDirectory(),
                                                    "LSGUIDesignerTest.lui.json"));
}
}  // namespace
TEST(GameUIDocument, TemplatesRoundTripWithoutLosingBindingsTranslationsOrAnimations) {
    for (const auto& D : {FWidgetBlueprint::MainMenu(), FWidgetBlueprint::HUD()}) {
        std::string Error;
        ASSERT_TRUE(D.Validate(Error)) << Error;
        FWidgetBlueprint Loaded;
        ASSERT_TRUE(FWidgetBlueprint::FromJson(D.ToJson(), Loaded, Error)) << Error;
        EXPECT_EQ(Loaded.ToJson(), D.ToJson());
    }
}
TEST(GameUIDocument, InvalidJsonIsTransactionalAndNestingIsBounded) {
    auto D = FWidgetBlueprint::HUD();
    const auto Before = D.ToJson();
    std::string Error;
    for (const auto& Bad :
         {std::string("{}"), std::string("{\"version\":99}"), Before.substr(0, Before.size() - 3),
          std::string(500, '[') + "0" + std::string(500, ']'),
          std::string(FWidgetBlueprint::MaxBytes + 1, 'x')}) {
        EXPECT_FALSE(FWidgetBlueprint::FromJson(Bad, D, Error));
        EXPECT_EQ(Before, D.ToJson());
        EXPECT_FALSE(Error.empty());
    }
    auto Bad = Before;
    const auto At = Bad.find("\"fontSize\": 28");
    ASSERT_NE(At, std::string::npos);
    Bad.replace(At, 14, "\"fontSize\": []");
    EXPECT_FALSE(FWidgetBlueprint::FromJson(Bad, D, Error));
    EXPECT_EQ(Before, D.ToJson());
}
TEST(GameUIDocument, RejectsCyclesDuplicateIdentityMissingParentsAndLeafParents) {
    const auto Good = FWidgetBlueprint::MainMenu();
    std::string Error;
    auto D = Good;
    D.Nodes[1].Id = D.Nodes[0].Id;
    EXPECT_FALSE(D.Validate(Error));
    D = Good;
    D.Nodes[1].Name = D.Nodes[0].Name;
    EXPECT_FALSE(D.Validate(Error));
    D = Good;
    D.Nodes[0].Parent = 1;
    EXPECT_FALSE(D.Validate(Error));
    D = Good;
    D.Nodes[1].Parent = 99;
    EXPECT_FALSE(D.Validate(Error));
    D = Good;
    D.Nodes[2].Parent = 2;
    EXPECT_FALSE(D.Validate(Error));
    D = Good;
    D.Nodes[1].Parent = 3;
    D.Nodes[2].Parent = 2;
    EXPECT_FALSE(D.Validate(Error));
    D = Good;
    D.Nodes[1].Parent = 0;
    EXPECT_FALSE(D.Validate(Error));
}
TEST(GameUIDocument, RejectsNonfiniteRangesInvalidUtf8AndOversizedMemory) {
    const auto Good = FWidgetBlueprint::HUD();
    std::string Error;
    auto D = Good;
    D.Nodes[1].Value = std::numeric_limits<float>::quiet_NaN();
    EXPECT_FALSE(D.Validate(Error));
    D = Good;
    D.Nodes[1].Layout.AnchorMax.X = 2;
    EXPECT_FALSE(D.Validate(Error));
    D = Good;
    D.Nodes[1].Text = "\xc0\xaf";
    EXPECT_FALSE(D.Validate(Error));
    D = Good;
    D.Nodes[1].Text = std::string("A\0B", 3);
    EXPECT_FALSE(D.Validate(Error));
    D = Good;
    D.Nodes[1].Items.assign(5000, std::string(4096, 'a'));
    EXPECT_FALSE(D.Validate(Error));
    D = Good;
    D.Animations[0].Keys[1].Time = 0;
    EXPECT_FALSE(D.Validate(Error));
}
TEST(GameUIDocument, AtomicFileSaveLoadPreservesDocumentAndRejectsMissingFile) {
    const auto D = FWidgetBlueprint::HUD();
    std::string Error;
    FWidgetBlueprint Loaded;
    ASSERT_TRUE(D.Save(TempPath(), Error)) << Error;
    ASSERT_TRUE(FWidgetBlueprint::Load(TempPath(), Loaded, Error)) << Error;
    EXPECT_EQ(Loaded.ToJson(), D.ToJson());
    EXPECT_TRUE(FPlatformFile::RemoveFile(LString(TempPath().c_str())));
    EXPECT_FALSE(FWidgetBlueprint::Load(TempPath(), Loaded, Error));
    EXPECT_EQ(Loaded.ToJson(), D.ToJson());
}
TEST(GameUILayout, AnchorsSupportCenteredBottomRightAndStretchedMargins) {
    FWidgetLayout L;
    L.AnchorMin = L.AnchorMax = {.5f, .5f};
    L.Alignment = {.5f, .5f};
    L.Offsets = {0, 0, 100, 40};
    EXPECT_EQ(ResolveAnchors(L, {10, 20, 400, 200}), (FRect{160, 100, 100, 40}));
    L.AnchorMin = L.AnchorMax = {1, 1};
    L.Alignment = {1, 1};
    L.Offsets = {-10, -20, 100, 40};
    EXPECT_EQ(ResolveAnchors(L, {0, 0, 400, 200}), (FRect{290, 140, 100, 40}));
    L.AnchorMin = {};
    L.AnchorMax = {1, 1};
    L.Alignment = {};
    L.Offsets = {10, 20, 30, 40};
    EXPECT_EQ(ResolveAnchors(L, {0, 0, 400, 200}), (FRect{10, 20, 360, 140}));
}
TEST(GameUILayout, SafeZoneAndDpiKeepHudInBoundsAcrossPhoneTabletAndPortrait) {
    FGameUI Player;
    std::string Error;
    ASSERT_TRUE(Player.SetBlueprint(FWidgetBlueprint::HUD(), Error));
    FDrawList Draw;
    Player.GetData()->Fields["Health"] = .65f;
    for (const auto Size : {FVector2{1280, 720}, {2400, 1080}, {720, 1280}, {2048, 1536}}) {
        Player.Frame(Size, FMargin(40, 20, 40, 20), 0, Draw);
        const auto Scale = Player.GetDPIScale();
        const auto Logical = Player.GetLogicalSize();
        const auto Health = Player.GetWidget(2)->GetGeometry().Bounds,
                   Action = Player.GetWidget(4)->GetGeometry().Bounds;
        EXPECT_GE(Health.X * Scale, 40);
        EXPECT_GE(Health.Y * Scale, 20);
        EXPECT_LE((Action.X + Action.W) * Scale, Size.X - 40);
        EXPECT_LE((Action.Y + Action.H) * Scale, Size.Y - 20);
        EXPECT_GT(Logical.X, 0);
        EXPECT_FALSE(Draw.empty());
    }
}
TEST(GameUIRuntime, ButtonActionsUsePhysicalPixelsAndCancelDoesNotClick) {
    FGameUI Player;
    std::string Error;
    ASSERT_TRUE(Player.SetBlueprint(FWidgetBlueprint::MainMenu(), Error));
    FDrawList Draw;
    int Actions = 0;
    Player.GetData()->OnAction = [&](const std::string& Action) {
        EXPECT_EQ(Action, "Play");
        ++Actions;
    };
    Player.Frame({1920, 1080}, FMargin{}, 0, Draw);
    const auto B = Player.GetWidget(3)->GetGeometry().Bounds;
    const auto Scale = Player.GetDPIScale();
    const float X = (B.X + B.W / 2) * Scale, Y = (B.Y + B.H / 2) * Scale;
    Player.RouteEvent(Pointer(EEventType::PointerDown, X, Y));
    Player.RouteEvent(Pointer(EEventType::PointerUp, X, Y));
    EXPECT_EQ(Actions, 1);
    Player.RouteEvent(Pointer(EEventType::PointerDown, X, Y));
    Player.GetApplication().CancelInput();
    Player.RouteEvent(Pointer(EEventType::PointerUp, X, Y));
    EXPECT_EQ(Actions, 1);
}
TEST(GameUIRuntime, BindingsAndLocalizedTextUpdateWithoutRebuildingWidgets) {
    auto D = FWidgetBlueprint::MainMenu();
    D.Nodes[1].VisibleBinding = "Visible";
    FGameUI Player;
    std::string Error;
    ASSERT_TRUE(Player.SetBlueprint(D, Error));
    FDrawList Draw;
    const auto ButtonWidget = Player.GetWidget(3);
    Player.SetLocale("hi");
    Player.GetData()->Fields["Status"] = std::string("Score: 123");
    Player.Frame({1280, 720}, FMargin{}, 0, Draw);
    EXPECT_TRUE(
        std::any_of(Draw.begin(), Draw.end(), [](const auto& E) { return E.Text == "खेलें"; }));
    EXPECT_TRUE(std::any_of(Draw.begin(), Draw.end(),
                            [](const auto& E) { return E.Text == "Score: 123"; }));
    Player.GetData()->Fields["Visible"] = false;
    Player.Frame({1280, 720}, FMargin{}, 0, Draw);
    EXPECT_EQ(Player.GetWidget(2)->GetParent()->GetVisibility(), EVisibility::Collapsed);
    EXPECT_EQ(Player.GetWidget(3), ButtonWidget);
}
TEST(GameUIRuntime, UnboundCheckboxSliderAndTextBoxRetainUserState) {
    auto D = FWidgetBlueprint::MainMenu();
    D.Nodes.resize(1);
    for (const auto K : {EWidgetKind::CheckBox, EWidgetKind::Slider, EWidgetKind::TextBox}) {
        FWidgetNode N;
        N.Id = static_cast<std::uint32_t>(D.Nodes.size() + 1);
        N.Parent = 1;
        N.Name = std::to_string(N.Id);
        N.Kind = K;
        N.Value = 0;
        N.Text = "A";
        N.Layout.Offsets = {40, static_cast<float>(D.Nodes.size() * 90), 300, 70};
        D.Nodes.push_back(N);
    }
    FGameUI Player;
    std::string Error;
    ASSERT_TRUE(Player.SetBlueprint(D, Error));
    FDrawList Draw;
    Player.Frame({1280, 720}, FMargin{}, 0, Draw);
    Click(Player.GetApplication(), Player.GetWidget(2)->GetGeometry().Bounds);
    const auto S = Player.GetWidget(3)->GetGeometry().Bounds;
    Player.RouteEvent(Pointer(EEventType::PointerDown, S.X + S.W * .8f, S.Y + 10));
    Player.RouteEvent(Pointer(EEventType::PointerUp, S.X + S.W * .8f, S.Y + 10));
    Click(Player.GetApplication(), Player.GetWidget(4)->GetGeometry().Bounds);
    FUIEvent E;
    E.Type = EEventType::Text;
    E.Text = "BC";
    Player.RouteEvent(E);
    Player.Frame({1280, 720}, FMargin{}, 0, Draw);
    Player.GetApplication().SetFocus({});
    Player.Frame({1280, 720}, FMargin{}, 0, Draw);
    EXPECT_TRUE(std::static_pointer_cast<SCheckBox>(Player.GetWidget(2))->IsChecked());
    EXPECT_NEAR(std::static_pointer_cast<SSlider>(Player.GetWidget(3))->GetValue(), .8f, .01f);
    EXPECT_EQ(std::static_pointer_cast<SEditableTextBox>(Player.GetWidget(4))->GetText(), "ABC");
}
TEST(GameUIRuntime, EveryPaletteWidgetInstantiatesWithCorrectSlateType) {
    auto D = FWidgetBlueprint::MainMenu();
    D.Nodes.resize(1);
    for (unsigned K = 0; K < 14; ++K) {
        FWidgetNode N;
        N.Id = K + 2;
        N.Parent = 1;
        N.Kind = static_cast<EWidgetKind>(K);
        N.Name = WidgetKindName(N.Kind);
        N.Items = {"one", "two"};
        D.Nodes.push_back(N);
    }
    FGameUI Player;
    std::string Error;
    ASSERT_TRUE(Player.SetBlueprint(D, Error)) << Error;
    FDrawList Draw;
    Player.Frame({1280, 720}, FMargin{}, 0, Draw);
    for (unsigned K = 0; K < 14; ++K) EXPECT_TRUE(Player.GetWidget(K + 2));
    EXPECT_EQ(Player.GetWidget(15)->GetTypeName(), "SListView");
    EXPECT_EQ(std::static_pointer_cast<SListView>(Player.GetWidget(15))->GetItemCount(), 2u);
}
TEST(GameUIAnimation, InterpolationLoopSeekPauseAndStopRestoreBinding) {
    FWidgetAnimation A{"test", 1, EAnimatedProperty::Value, false, {{0, 0}, {1, 1}, {2, 0}}};
    EXPECT_FLOAT_EQ(Evaluate(A, .5f), .5f);
    EXPECT_FLOAT_EQ(Evaluate(A, 4), 0);
    A.bLoop = true;
    EXPECT_FLOAT_EQ(Evaluate(A, 2.5f), .5f);
    FGameUI Player;
    std::string Error;
    ASSERT_TRUE(Player.SetBlueprint(FWidgetBlueprint::HUD(), Error));
    Player.GetData()->Fields["Health"] = .6f;
    ASSERT_TRUE(Player.PlayAnimation("HealthPulse"));
    Player.SeekAnimation(1);
    FDrawList Draw;
    Player.PauseAnimation();
    Player.Frame({1280, 720}, FMargin{}, .5, Draw);
    EXPECT_FLOAT_EQ(std::static_pointer_cast<SProgressBar>(Player.GetWidget(2))->GetValue(), .35f);
    EXPECT_FLOAT_EQ(Player.GetAnimationTime(), 1);
    Player.StopAnimation();
    Player.Frame({1280, 720}, FMargin{}, 0, Draw);
    EXPECT_FLOAT_EQ(std::static_pointer_cast<SProgressBar>(Player.GetWidget(2))->GetValue(), .6f);
}
TEST(GameUILayout, NestedLinearGridAndScrollSlotsUseTheDocumentHierarchy) {
    auto D = FWidgetBlueprint::MainMenu();
    D.Nodes.resize(1);
    FWidgetNode Panel;
    Panel.Id = 2;
    Panel.Parent = 1;
    Panel.Name = "Panel";
    Panel.Kind = EWidgetKind::VerticalBox;
    Panel.Layout.Offsets = {20, 30, 300, 200};
    D.Nodes.push_back(Panel);
    for (unsigned I = 0; I < 2; ++I) {
        FWidgetNode N;
        N.Id = I + 3;
        N.Parent = 2;
        N.Name = std::to_string(I);
        N.Layout.Offsets = {0, 0, 100, 60};
        N.Layout.Column = static_cast<int>(I);
        D.Nodes.push_back(N);
    }
    FGameUI Player;
    std::string Error;
    FDrawList Draw;
    ASSERT_TRUE(Player.SetBlueprint(D, Error));
    Player.Frame({1280, 720}, FMargin{}, 0, Draw);
    EXPECT_EQ(Player.GetWidget(3)->GetGeometry().Bounds, (FRect{20, 30, 300, 60}));
    EXPECT_EQ(Player.GetWidget(4)->GetGeometry().Bounds, (FRect{20, 90, 300, 60}));
    D.Nodes[1].Kind = EWidgetKind::Grid;
    ASSERT_TRUE(Player.SetBlueprint(D, Error));
    Player.Frame({1280, 720}, FMargin{}, 0, Draw);
    EXPECT_EQ(Player.GetWidget(4)->GetGeometry().Bounds, (FRect{170, 30, 150, 200}));
    D.Nodes[1].Kind = EWidgetKind::ScrollBox;
    D.Nodes.resize(3);
    D.Nodes[2].Layout.Offsets.H = 1000;
    ASSERT_TRUE(Player.SetBlueprint(D, Error));
    Player.Frame({1280, 720}, FMargin{}, 0, Draw);
    const auto Scroll = std::static_pointer_cast<SScrollBox>(Player.GetWidget(2));
    Scroll->SetScrollOffset(400);
    Player.Frame({1280, 720}, FMargin{}, 0, Draw);
    EXPECT_EQ(Player.GetWidget(3)->GetGeometry().Bounds.Y, -370);
    EXPECT_EQ(Player.GetWidget(3)->GetGeometry().Clip, (FRect{20, 30, 300, 200}));
}
TEST(GameUIAnimation, PositionAnimationMovesActualGeometryAndStopRestoresAnchorOffset) {
    auto D = FWidgetBlueprint::MainMenu();
    D.Animations.push_back({"Move", 3, EAnimatedProperty::X, false, {{0, 0}, {1, 200}}});
    FGameUI Player;
    std::string Error;
    FDrawList Draw;
    ASSERT_TRUE(Player.SetBlueprint(D, Error));
    Player.Frame({1280, 720}, FMargin{}, 0, Draw);
    const auto Original = Player.GetWidget(3)->GetGeometry().Bounds;
    ASSERT_TRUE(Player.PlayAnimation("Move"));
    Player.PauseAnimation();
    Player.SeekAnimation(.5f);
    Player.Frame({1280, 720}, FMargin{}, 0, Draw);
    EXPECT_FLOAT_EQ(Player.GetWidget(3)->GetGeometry().Bounds.X, Original.X + 100);
    Player.StopAnimation();
    Player.Frame({1280, 720}, FMargin{}, 0, Draw);
    EXPECT_EQ(Player.GetWidget(3)->GetGeometry().Bounds, Original);
}
TEST(UIDesignerEditing, AddDuplicateDeleteAndUndoRedoAreDocumentTransactions) {
    FUIDesigner Editor;
    const auto Initial = Editor.GetDocument().ToJson();
    ASSERT_TRUE(Editor.AddWidget(EWidgetKind::Button));
    const auto Added = Editor.GetSelected();
    EXPECT_EQ(Editor.GetDocument().Nodes.size(), 6u);
    ASSERT_TRUE(Editor.DuplicateSelected());
    EXPECT_NE(Editor.GetSelected(), Added);
    EXPECT_EQ(Editor.GetDocument().Nodes.size(), 7u);
    ASSERT_TRUE(Editor.DeleteSelected());
    EXPECT_EQ(Editor.GetDocument().Nodes.size(), 6u);
    ASSERT_TRUE(Editor.Undo());
    EXPECT_EQ(Editor.GetDocument().Nodes.size(), 7u);
    ASSERT_TRUE(Editor.Undo());
    EXPECT_EQ(Editor.GetDocument().Nodes.size(), 6u);
    ASSERT_TRUE(Editor.Undo());
    EXPECT_EQ(Editor.GetDocument().ToJson(), Initial);
    ASSERT_TRUE(Editor.Redo());
    EXPECT_EQ(Editor.GetDocument().Nodes.size(), 6u);
}
TEST(UIDesignerEditing, ReparentRejectsCyclesAndDeleteRemovesAnimationTargets) {
    FUIDesigner Editor;
    ASSERT_TRUE(Editor.AddWidget(EWidgetKind::Canvas));
    const auto Parent = Editor.GetSelected();
    ASSERT_TRUE(Editor.AddWidget(EWidgetKind::Canvas));
    const auto Child = Editor.GetSelected();
    Editor.Select(Parent);
    EXPECT_FALSE(Editor.ReparentSelected(Child));
    Editor.Select(Child);
    EXPECT_TRUE(Editor.ReparentSelected(1));
    auto D = Editor.GetDocument();
    D.Animations.push_back({"remove", Child, EAnimatedProperty::Value, false, {{0, 0}, {1, 1}}});
    ASSERT_TRUE(Editor.SetDocument(D));
    Editor.Select(Child);
    ASSERT_TRUE(Editor.DeleteSelected());
    EXPECT_TRUE(Editor.GetDocument().Animations.empty());
}
TEST(UIDesignerEditing, SaveOpenAndDirtyStateFollowUndoHistory) {
    FUIDesigner Editor;
    Editor.SetStoragePath(TempPath());
    EXPECT_TRUE(Editor.IsDirty());
    ASSERT_TRUE(Editor.Save());
    EXPECT_FALSE(Editor.IsDirty());
    ASSERT_TRUE(Editor.AddWidget(EWidgetKind::Image));
    EXPECT_TRUE(Editor.IsDirty());
    ASSERT_TRUE(Editor.Undo());
    EXPECT_FALSE(Editor.IsDirty());
    ASSERT_TRUE(Editor.Redo());
    ASSERT_TRUE(Editor.Open());
    EXPECT_FALSE(Editor.IsDirty());
    EXPECT_EQ(Editor.GetDocument().Nodes.size(), 5u);
    EXPECT_TRUE(FPlatformFile::RemoveFile(LString(TempPath().c_str())));
}
TEST(UIDesignerInteraction, CanvasDragRecordsOneUndoAndPreviewRoutesGameButton) {
    FUIDesigner Editor;
    FDrawList Draw;
    Editor.Frame({1000, 600}, 0, Draw);
    Editor.Frame({1000, 600}, 0, Draw); // Resolve the toolbar's viewport-dependent wrap.
    const auto P = Editor.GetPreviewBounds(),
               B = Editor.GetPreview().GetWidget(3)->GetGeometry().Bounds;
    const auto S = Editor.GetPreview().GetLogicalSize();
    const float Zoom = P.W / S.X, X = P.X + (B.X + B.W / 2) * Zoom,
                Y = P.Y + (B.Y + B.H / 2) * Zoom;
    const auto Original = Editor.GetDocument().Find(3)->Layout.Offsets;
    auto& App = Editor.GetApplication();
    App.RouteEvent(Pointer(EEventType::PointerDown, X, Y));
    App.RouteEvent(Pointer(EEventType::PointerMove, X + 10, Y + 10));
    Editor.Frame({1000, 600}, 0, Draw);
    App.RouteEvent(Pointer(EEventType::PointerMove, X + 20, Y + 10));
    App.RouteEvent(Pointer(EEventType::PointerUp, X + 20, Y + 10));
    EXPECT_EQ(Editor.GetSelected(), 3u);
    EXPECT_GT(Editor.GetDocument().Find(3)->Layout.Offsets.X, Original.X);
    ASSERT_TRUE(Editor.Undo());
    EXPECT_EQ(Editor.GetDocument().Find(3)->Layout.Offsets, Original);
    Editor.Frame({1000, 600}, 0, Draw);
    Editor.SetInteractive(true);
    Editor.Frame({1000, 600}, 0, Draw);
    const auto PreviewBounds = Editor.GetPreviewBounds();
    const auto ButtonBounds = Editor.GetPreview().GetWidget(3)->GetGeometry().Bounds;
    const float PreviewZoom = PreviewBounds.W / Editor.GetPreview().GetLogicalSize().X;
    const float PreviewX = PreviewBounds.X + (ButtonBounds.X + ButtonBounds.W / 2) * PreviewZoom;
    const float PreviewY = PreviewBounds.Y + (ButtonBounds.Y + ButtonBounds.H / 2) * PreviewZoom;
    App.RouteEvent(Pointer(EEventType::PointerDown, PreviewX, PreviewY));
    ASSERT_TRUE(Editor.GetPreview().GetApplication().GetCapture());
    App.RouteEvent(Pointer(EEventType::PointerUp, PreviewX, PreviewY));
    EXPECT_EQ(Editor.GetActionCount(), 1u);
}
TEST(UIDesignerLayout, PhonePortraitAndLargeScreensKeepCanvasVisibleAndToolsLabelPhases) {
    FUIDesigner Editor;
    FDrawList Draw;
    for (auto S : {FVector2{780, 290}, {360, 640}, {1400, 800}}) {
        Editor.Frame(S, 0, Draw);
        const auto B = Editor.GetSurfaceBounds();
        EXPECT_GT(B.W, 100);
        EXPECT_GT(B.H, 40);
        EXPECT_LE(B.X + B.W, S.X + 1);
        EXPECT_LE(B.Y + B.H, S.Y + 1);
    }
    Editor.Frame({1000, 600}, 0, Draw);
    auto Tools = FindButton(Editor.GetApplication().GetRoot(), "Coming Soon");
    ASSERT_TRUE(Tools);
    Click(Editor.GetApplication(), Tools->GetGeometry().Bounds);
    Editor.Frame({1000, 600}, 0, Draw);
    for (const auto& T : PlannedTools()) {
        const auto Name = std::string(T.Name) + " - Coming Soon - Phase " + T.Phases;
        const auto W = FindButton(Editor.GetApplication().GetRoot(), Name);
        ASSERT_TRUE(W) << Name;
        EXPECT_FALSE(W->IsEnabled());
    }
}
