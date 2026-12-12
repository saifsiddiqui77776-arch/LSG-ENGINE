#include "Docking.h"
#include "Controls.h"
#include "Files/PlatformFile.h"
#include <gtest/gtest.h>

using namespace LSG::Slate;
namespace {
FUIEvent Pointer(EEventType Type, LSG::Slate::FVector2 Position) { FUIEvent E; E.Type = Type; E.Position = Position; return E; }
LSG::Slate::FVector2 Center(FRect B) { return {B.X + B.W / 2, B.Y + B.H / 2}; }
void Click(FSlateApplication& App, LSG::Slate::FVector2 P) {
    App.RouteEvent(Pointer(EEventType::PointerDown, P)); App.RouteEvent(Pointer(EEventType::PointerUp, P));
}
void Drag(FSlateApplication& App, LSG::Slate::FVector2 From, LSG::Slate::FVector2 To) {
    ASSERT_TRUE(App.RouteEvent(Pointer(EEventType::PointerDown, From)));
    ASSERT_TRUE(App.GetCapture());
    ASSERT_TRUE(App.RouteEvent(Pointer(EEventType::PointerMove, To)));
    ASSERT_TRUE(App.RouteEvent(Pointer(EEventType::PointerUp, To)));
    EXPECT_FALSE(App.GetCapture());
}
const FDockNode* FindTab(const FDockNode& Node, const std::string& Id) {
    if (std::find(Node.Tabs.begin(), Node.Tabs.end(), Id) != Node.Tabs.end()) return &Node;
    for (const auto& Child : Node.Children) if (auto* Found = FindTab(Child, Id)) return Found;
    return nullptr;
}
}
TEST(SlateDocking, DragOutlinerBottomFloatDetailsAndRestore) {
    FDockingDemo Demo; FDrawList Draw; auto Workspace = Demo.GetWorkspace(); auto Manager = Demo.GetManager(); auto& App = Demo.GetApplication();
    Demo.Frame({800, 420}, .016, Draw);
    const auto View = Workspace->GetContentBounds("Viewport");
    const auto Outliner = Workspace->GetTabBounds("Outliner");
    Drag(App, {Outliner.X + 10, Outliner.Y + 10}, {View.X + View.W / 2, View.Y + View.H - 3});
    Demo.Frame({800, 420}, .016, Draw);
    EXPECT_GT(Workspace->GetContentBounds("Outliner").Y, Workspace->GetContentBounds("Viewport").Y);
    const auto Details = Workspace->GetTabBounds("Details");
    Drag(App, {Details.X + 10, Details.Y + 10}, {340, 10});
    Demo.Frame({800, 420}, .016, Draw);
    EXPECT_EQ(Manager->GetLayout().Tabs.at("Details").Placement, ETabPlacement::Floating);
    const auto Json = Manager->SaveJson(); ASSERT_FALSE(Json.empty());
    FDockingDemo Restart; ASSERT_TRUE(Restart.GetManager()->RestoreJson(Json)); Restart.Frame({800, 420}, .016, Draw);
    EXPECT_EQ(Json, Restart.GetManager()->SaveJson());
    EXPECT_EQ(Workspace->GetContentBounds("Details"), Restart.GetWorkspace()->GetContentBounds("Details"));
    EXPECT_EQ(Workspace->GetContentBounds("Outliner"), Restart.GetWorkspace()->GetContentBounds("Outliner"));
}
TEST(SlateDocking, EverySplitDirectionAndMergePreservesUniqueTabs) {
    for (auto Edge : {EDockEdge::Left, EDockEdge::Right, EDockEdge::Top, EDockEdge::Bottom, EDockEdge::Center}) {
        FDockingDemo Demo; auto M = Demo.GetManager();
        const auto* View = FindTab(M->GetLayout().Root, "Viewport"); ASSERT_NE(View, nullptr);
        const unsigned Target = View->Id;
        ASSERT_TRUE(M->DockTab("Outliner", Target, Edge));
        ASSERT_NE(FindTab(M->GetLayout().Root, "Outliner"), nullptr);
        ASSERT_TRUE(M->RestoreJson(M->SaveJson()));
        ASSERT_TRUE(M->CloseTab("Outliner")); ASSERT_TRUE(M->OpenTab("Outliner"));
        ASSERT_TRUE(M->RestoreJson(M->SaveJson()));
    }
}
TEST(SlateDocking, EmptyWorkspaceCanReopenTabs) {
    FDockingDemo Demo; auto M = Demo.GetManager();
    for (const auto& [Id, Definition] : M->GetDefinitions()) { (void)Definition; ASSERT_TRUE(M->CloseTab(Id)); }
    ASSERT_TRUE(M->RestoreJson(M->SaveJson())); ASSERT_TRUE(M->OpenTab("Viewport"));
    EXPECT_EQ(M->GetLayout().Root.Active, "Viewport");
}
TEST(SlateDocking, RestoreRejectsCorruptUnknownAndDuplicateStateTransactionally) {
    FDockingDemo Demo; auto M = Demo.GetManager(); const auto Before = M->SaveJson(); const auto Revision = M->GetRevision();
    std::vector<std::string> Invalid = {"", "{", "[]", std::string(65537, ' ')};
    auto Unknown = Before; Unknown.replace(Unknown.find("Viewport"), 8, "BadPanel"); Invalid.push_back(Unknown);
    auto Version = Before; Version.replace(Version.rfind("\"version\": 1"), 12, "\"version\": 9"); Invalid.push_back(Version);
    auto Ratio = Before; const auto RatioAt = Ratio.find("\"ratio\":"); const auto End = Ratio.find(',', RatioAt); Ratio.replace(RatioAt, End - RatioAt, "\"ratio\": 5"); Invalid.push_back(Ratio);
    auto Duplicate = Before; const auto Tabs = Duplicate.find("\"tabs\": ["); const auto Close = Duplicate.find(']', Tabs); Duplicate.insert(Close, ", \"Viewport\""); Invalid.push_back(Duplicate);
    std::string Deep = "0"; for (unsigned I = 0; I < 100; ++I) Deep = "[" + Deep + "]"; Invalid.push_back(Deep);
    for (const auto& Text : Invalid) { EXPECT_FALSE(M->RestoreJson(Text)); EXPECT_EQ(Before, M->SaveJson()); EXPECT_EQ(Revision, M->GetRevision()); }
}
TEST(SlateDocking, AtomicFileSurvivesNewManagerAndRejectsBadReplacement) {
    const auto Path = FPlatformFile::CombinePaths(FPlatformFile::GetTempDirectory(), "LSGPhase10-Layout.json");
    FDockingDemo Demo; ASSERT_TRUE(Demo.GetManager()->FloatTab("Details", {40, 60, 240, 180}));
    ASSERT_TRUE(Demo.GetManager()->SaveFile(*Path));
    FDockingDemo Restart; ASSERT_TRUE(Restart.GetManager()->RestoreFile(*Path)); EXPECT_EQ(Demo.GetManager()->SaveJson(), Restart.GetManager()->SaveJson());
    ASSERT_TRUE(FPlatformFile::WriteStringToFile(Path, "{corrupt")); const auto Before = Restart.GetManager()->SaveJson();
    EXPECT_FALSE(Restart.GetManager()->RestoreFile(*Path)); EXPECT_EQ(Before, Restart.GetManager()->SaveJson());
    EXPECT_TRUE(FPlatformFile::RemoveFile(Path));
}
TEST(SlateDocking, PhoneTabletAndModeDefaultsWithNomadTab) {
    FDockingDemo Demo; auto M = Demo.GetManager();
    ASSERT_TRUE(M->ResetLayout("Level", ELayoutPreset::Phone));
    EXPECT_EQ(M->GetLayout().Tabs.at("Outliner").Placement, ETabPlacement::LeftSide);
    EXPECT_EQ(M->GetLayout().Tabs.at("Details").Placement, ETabPlacement::RightSide);
    EXPECT_EQ(M->GetLayout().Tabs.at("ContentDrawer").Placement, ETabPlacement::Drawer);
    ASSERT_TRUE(M->ResetLayout("Asset", ELayoutPreset::Tablet)); ASSERT_TRUE(M->OpenTab("LayoutHelp"));
    EXPECT_FALSE(M->OpenTab("Outliner"));
    EXPECT_EQ(M->GetLayout().Mode, "Asset"); EXPECT_FALSE(M->ResetLayout("Unknown", ELayoutPreset::Phone));
}
TEST(SlateDocking, PointerCancelLeavesLayoutAndReleasesCapture) {
    FDockingDemo Demo; FDrawList Draw; Demo.Frame({800, 420}, .016, Draw); const auto Before = Demo.GetManager()->SaveJson();
    const auto B = Demo.GetWorkspace()->GetTabBounds("Outliner"); auto& App = Demo.GetApplication();
    App.RouteEvent(Pointer(EEventType::PointerDown, {B.X + 4, B.Y + 4})); App.RouteEvent(Pointer(EEventType::PointerMove, {300, 200})); App.CancelInput();
    EXPECT_FALSE(App.GetCapture());
    // Activation is permitted; a canceled drag never changes placement or split geometry.
    EXPECT_EQ(Before, Demo.GetManager()->SaveJson());
}
TEST(SlateDocking, SidePanelsEdgeSwipeDrawerAndOutsideDismissal) {
    FDockingDemo Demo; auto M = Demo.GetManager(); auto W = Demo.GetWorkspace(); auto& App = Demo.GetApplication(); FDrawList Draw;
    ASSERT_TRUE(M->ResetLayout("Level", ELayoutPreset::Phone)); Demo.Frame({800, 420}, .016, Draw);
    Click(App, Center(W->GetTabBounds("ContentDrawer"))); Demo.Frame({800, 420}, .016, Draw);
    EXPECT_GT(W->GetContentBounds("ContentDrawer").H, 0);
    Click(App, {400, 40}); Demo.Frame({800, 420}, .016, Draw); EXPECT_EQ(W->GetContentBounds("ContentDrawer").H, 0);
    Drag(App, {2, 300}, {100, 300}); Demo.Frame({800, 420}, .016, Draw); EXPECT_GT(W->GetContentBounds("Outliner").W, 0);
    FUIEvent Escape; Escape.Type = EEventType::KeyDown; Escape.Key = EKey::Escape; App.RouteEvent(Escape); Demo.Frame({800, 420}, .016, Draw);
    EXPECT_EQ(W->GetContentBounds("Outliner").W, 0);
}
TEST(SlateDocking, WindowMenuReopensClosedTabAndContextFloats) {
    FDockingDemo Demo; auto M = Demo.GetManager(); auto W = Demo.GetWorkspace(); auto& App = Demo.GetApplication(); FDrawList Draw;
    ASSERT_TRUE(M->CloseTab("Details")); Demo.Frame({800, 420}, .016, Draw);
    Click(App, Center(W->GetWindowMenuBounds())); Demo.Frame({800, 420}, .016, Draw);
    // Sorted registry: ContentDrawer, Details, LayoutHelp, Outliner, Viewport.
    Click(App, {40, 28 + 28 + 10}); Demo.Frame({800, 420}, .016, Draw);
    EXPECT_EQ(M->GetLayout().Tabs.at("Details").Placement, ETabPlacement::Docked);
    const auto Header = W->GetTabBounds("Details"); auto Event = Pointer(EEventType::PointerDown, {Header.X + 6, Header.Y + 8}); Event.bSecondary = true;
    App.RouteEvent(Event); Demo.Frame({800, 420}, .016, Draw);
    Click(App, {Header.X + 12, Header.Y + Header.H + 12}); Demo.Frame({800, 420}, .016, Draw);
    EXPECT_EQ(M->GetLayout().Tabs.at("Details").Placement, ETabPlacement::Floating);
}
TEST(SlateDocking, ModalBlocksBackgroundCommandsAndTrapsKeyboardFocus) {
    FDockingDemo Demo; auto W = Demo.GetWorkspace(); auto& App = Demo.GetApplication(); FDrawList Draw; Demo.Frame({800, 420}, .016, Draw);
    auto Dialog = std::make_shared<SVerticalBox>(); auto A = std::make_shared<SButton>(); auto B = std::make_shared<SButton>();
    A->SetText(std::string("One")); B->SetText(std::string("Two")); Dialog->AddSlot(FSlot{.Widget = A}); Dialog->AddSlot(FSlot{.Widget = B});
    int CommandCount = 0; auto Commands = std::make_shared<FUICommandList>();
    Commands->Register({"Background", "Background", {EKey::Home, false, false, false}, [&] { ++CommandCount; }, {}, {}}); App.SetCommands(Commands);
    bool bAccepted = false; ASSERT_TRUE(W->ShowModal("Confirm layout", Dialog, [&](bool bValue) { bAccepted = bValue; })); Demo.Frame({800, 420}, .016, Draw);
    Click(App, Center(W->GetWindowMenuBounds())); EXPECT_TRUE(W->IsModalOpen());
    FUIEvent Key; Key.Type = EEventType::KeyDown; Key.Key = EKey::Tab;
    App.RouteEvent(Key); EXPECT_EQ(App.GetFocus(), A); App.RouteEvent(Key); EXPECT_EQ(App.GetFocus(), B); App.RouteEvent(Key); EXPECT_EQ(App.GetFocus(), A);
    Key.Key = EKey::Home; App.RouteEvent(Key); EXPECT_EQ(CommandCount, 0);
    Key.Key = EKey::Enter; App.RouteEvent(Key); EXPECT_TRUE(bAccepted); EXPECT_FALSE(W->IsModalOpen());
}
TEST(SlateDocking, ToastsAreBoundedExpireAndDoNotCaptureInput) {
    FDockingDemo Demo; auto W = Demo.GetWorkspace(); FDrawList Draw;
    for (unsigned I = 0; I < 20; ++I) W->Notify("Saved", .1);
    EXPECT_EQ(W->GetToastCount(), 8u); Demo.Frame({800, 420}, .2, Draw); EXPECT_EQ(W->GetToastCount(), 0u);
    EXPECT_FALSE(Demo.GetApplication().GetCapture());
}
TEST(SlateDocking, SplitRatioAndFloatingBoundsRejectInvalidNumbers) {
    FDockingDemo Demo; auto M = Demo.GetManager(); const unsigned Root = M->GetLayout().Root.Id;
    EXPECT_FALSE(M->SetSplitRatio(Root, NAN)); ASSERT_TRUE(M->SetSplitRatio(Root, 10)); EXPECT_FLOAT_EQ(M->GetLayout().Root.Ratio, .9f);
    EXPECT_FALSE(M->FloatTab("Details", {0, 0, INFINITY, 100})); EXPECT_FALSE(M->FloatTab("Details", {0, 0, -10, 100}));
    EXPECT_FALSE(M->DockTab("Unknown", Root, EDockEdge::Bottom)); EXPECT_FALSE(M->DockTab("Details", 999, EDockEdge::Bottom));
}
TEST(SlateDocking, FloatingWindowsClampAfterResizeAndFactoryIsReused) {
    FDockingDemo Demo; auto M = Demo.GetManager(); auto W = Demo.GetWorkspace(); FDrawList Draw;
    ASSERT_TRUE(M->FloatTab("Details", {2000, 1000, 700, 500})); Demo.Frame({320, 180}, .016, Draw);
    const auto Header = W->GetTabBounds("Details"); EXPECT_GE(Header.X, 0); EXPECT_GE(Header.Y, 28); EXPECT_LE(Header.X + Header.W, 320);
    const auto Before = W->GetChildren().size();
    for (unsigned I = 0; I < 20; ++I) { ASSERT_TRUE(M->CloseTab("Details")); ASSERT_TRUE(M->OpenTab("Details")); Demo.Frame({320, 180}, .016, Draw); }
    EXPECT_EQ(W->GetChildren().size(), Before);
}
TEST(SlateDocking, ActualSplitAndFloatingResizeSurviveRoundTrip) {
    FDockingDemo Demo; auto M = Demo.GetManager(); auto W = Demo.GetWorkspace(); auto& App = Demo.GetApplication(); FDrawList Draw;
    Demo.Frame({800, 420}, .016, Draw);
    const auto View = W->GetContentBounds("Viewport"), Outliner = W->GetTabBounds("Outliner");
    const float Before = M->GetLayout().Root.Ratio;
    Drag(App, {View.X + View.W + 3, Outliner.Y + 90}, {View.X + View.W - 60, Outliner.Y + 90});
    EXPECT_LT(M->GetLayout().Root.Ratio, Before);
    ASSERT_TRUE(M->FloatTab("Details", {100, 70, 260, 180})); Demo.Frame({800, 420}, .016, Draw);
    const auto Content = W->GetContentBounds("Details");
    Drag(App, {Content.X + Content.W - 4, Content.Y + Content.H - 4}, {Content.X + Content.W + 30, Content.Y + Content.H + 20});
    EXPECT_GT(M->GetLayout().Tabs.at("Details").Bounds.W, 260);
    EXPECT_GT(M->GetLayout().Tabs.at("Details").Bounds.H, 180);
    EXPECT_TRUE(M->RestoreJson(M->SaveJson()));
}
TEST(SlateDocking, FloatingContentOccludesUnderlyingTabInput) {
    FDockingDemo Demo; auto M = Demo.GetManager(); auto W = Demo.GetWorkspace(); auto& App = Demo.GetApplication(); FDrawList Draw;
    Demo.Frame({800, 420}, .016, Draw); const auto Header = W->GetTabBounds("Outliner");
    ASSERT_TRUE(M->FloatTab("Details", {Header.X - 10, 28, 260, 200})); Demo.Frame({800, 420}, .016, Draw);
    // Move the floating window's body over the underlying root split handle.
    const auto View = W->GetContentBounds("Viewport");
    const auto Before = M->SaveJson();
    Click(App, {View.X + View.W + 3, 110});
    EXPECT_FALSE(App.GetCapture()); EXPECT_EQ(Before, M->SaveJson());
}
TEST(SlateDocking, LifecycleCancellationRollsBackLiveSplitterResize) {
    FDockingDemo Demo; auto M = Demo.GetManager(); auto W = Demo.GetWorkspace(); auto& App = Demo.GetApplication(); FDrawList Draw;
    Demo.Frame({800, 420}, .016, Draw); const auto Before = M->SaveJson();
    const auto View = W->GetContentBounds("Viewport");
    App.RouteEvent(Pointer(EEventType::PointerDown, {View.X + View.W + 3, 100}));
    ASSERT_TRUE(App.GetCapture()); App.RouteEvent(Pointer(EEventType::PointerMove, {View.X + View.W - 60, 100}));
    EXPECT_NE(Before, M->SaveJson()); App.CancelInput(); EXPECT_EQ(Before, M->SaveJson());
}
TEST(SlateDocking, ShortPhoneMenuScrollReachesPresetEntries) {
    FDockingDemo Demo; auto W = Demo.GetWorkspace(); auto& App = Demo.GetApplication(); FDrawList Draw;
    Demo.Frame({380, 136}, .016, Draw); Click(App, Center(W->GetWindowMenuBounds())); Demo.Frame({380, 136}, .016, Draw);
    Drag(App, {100, 110}, {100, 10}); Demo.Frame({380, 136}, .016, Draw);
    // The eight-row menu scrolls to its 88px maximum, making row five accessible.
    Click(App, {100, 5 * 28.0f - 88 + 10}); Demo.Frame({380, 136}, .016, Draw);
    EXPECT_EQ(Demo.GetManager()->GetLayout().Preset, ELayoutPreset::Phone);
}
TEST(SlateDocking, FloatingHeaderMovesOverAreaCenterWithoutRedocking) {
    FDockingDemo Demo; auto M = Demo.GetManager(); auto W = Demo.GetWorkspace(); auto& App = Demo.GetApplication(); FDrawList Draw;
    ASSERT_TRUE(M->FloatTab("Details", {40, 40, 240, 140})); Demo.Frame({800, 420}, .016, Draw);
    const auto Header = W->GetTabBounds("Details"); const auto View = W->GetContentBounds("Viewport");
    Drag(App, {Header.X + 20, Header.Y + 10}, Center(View)); Demo.Frame({800, 420}, .016, Draw);
    EXPECT_EQ(M->GetLayout().Tabs.at("Details").Placement, ETabPlacement::Floating);
    EXPECT_NE(M->GetLayout().Tabs.at("Details").Bounds.X, 40);
}
