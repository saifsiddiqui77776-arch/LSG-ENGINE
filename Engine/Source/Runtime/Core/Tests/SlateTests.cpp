#include <gtest/gtest.h>

#include "Gallery.h"

#include <chrono>
#include <iostream>
#include <set>

using namespace LSG::Slate;
namespace {
std::shared_ptr<SBox> Fixed(float X, float Y) {
    auto Box = std::make_shared<SBox>(); Box->SetSize({X, Y}); return Box;
}
void Layout(FWidget Root, float X = 400, float Y = 300) {
    Root->Prepass(); Root->Arrange({{0, 0, X, Y}, {0, 0, X, Y}, 1});
}
FUIEvent Pointer(EEventType Type, float X, float Y) {
    FUIEvent E; E.Type = Type; E.Position = {X, Y}; return E;
}
FUIEvent Key(EKey K, bool bShift = false) {
    FUIEvent E; E.Type = EEventType::KeyDown; E.Key = K; E.bShift = bShift; return E;
}
void Names(FWidget Widget, std::set<std::string>& Out) {
    Out.insert(Widget->GetTypeName()); for (auto& C : Widget->GetChildren()) Names(C, Out);
}
class SRouteProbe : public SCompoundWidget {
public:
    std::vector<std::string>* Trace = nullptr;
    std::string Name;
    bool bHandle = false;
    FReply OnPreviewEvent(const FUIEvent&) override { Trace->push_back("T" + Name); return {}; }
    FReply OnEvent(const FUIEvent&) override { Trace->push_back("B" + Name); return bHandle ? FReply::Handled() : FReply{}; }
};
}
TEST(SlateLayout, OwnershipRejectsCyclesAndMultipleParents) {
    auto A = std::make_shared<SCompoundWidget>(), B = std::make_shared<SCompoundWidget>(), C = std::make_shared<SCompoundWidget>();
    A->SetContent(B); B->SetContent(A); EXPECT_EQ(B->GetContent(), nullptr);
    C->SetContent(B); EXPECT_EQ(C->GetContent(), nullptr);
    A->SetContent({}); C->SetContent(B); EXPECT_EQ(B->GetParent(), C);
    std::weak_ptr<SWidget> Weak = B; B.reset(); C.reset(); EXPECT_TRUE(Weak.expired());
}
TEST(SlateLayout, TwoPassPaddingAlignmentAndWeightedSlots) {
    auto Root = std::make_shared<SHorizontalBox>(); auto A = Fixed(50, 20), B = Fixed(20, 30);
    Root->AddSlot(FSlot{.Widget = A, .Padding = FMargin(5)});
    Root->AddSlot(FSlot{.Widget = B, .Horizontal = EAlignment::Center, .Vertical = EAlignment::End, .Fill = 1});
    Layout(Root, 200, 80); EXPECT_EQ(Root->GetDesiredSize(), (FVector2{80, 30}));
    EXPECT_EQ(A->GetGeometry().Bounds, (FRect{5, 5, 50, 70}));
    EXPECT_EQ(B->GetGeometry().Bounds, (FRect{120, 50, 20, 30}));
}
TEST(SlateLayout, BoundAttributeInvalidatesAncestorsAndCachesStableFrames) {
    std::string Value = "A"; auto Text = std::make_shared<STextBlock>();
    Text->SetText(TAttribute<std::string>(std::function<std::string()>([&] { return Value; })));
    auto Root = std::make_shared<SBox>(); Root->SetContent(Text); Layout(Root);
    FDrawList Draw; Root->Paint(Draw); const auto Measures = Root->GetMeasureCount(), Paints = Text->GetPaintCount();
    Layout(Root); Root->Paint(Draw); EXPECT_EQ(Root->GetMeasureCount(), Measures); EXPECT_EQ(Text->GetPaintCount(), Paints);
    Value = "A LONGER LABEL"; Layout(Root); Root->Paint(Draw);
    EXPECT_GT(Root->GetMeasureCount(), Measures); EXPECT_GT(Text->GetPaintCount(), Paints); EXPECT_GT(Root->GetDesiredSize().X, 80);
}
TEST(SlateLayout, HiddenReservesSpaceCollapsedDoesNot) {
    auto Root = std::make_shared<SVerticalBox>(); auto A = Fixed(20, 30), B = Fixed(20, 40);
    Root->AddSlot(FSlot{.Widget = A}); Root->AddSlot(FSlot{.Widget = B});
    A->SetVisibility(EVisibility::Hidden); Layout(Root); EXPECT_EQ(Root->GetDesiredSize().Y, 70);
    A->SetVisibility(EVisibility::Collapsed); Layout(Root); EXPECT_EQ(Root->GetDesiredSize().Y, 40); EXPECT_EQ(B->GetGeometry().Bounds.Y, 0);
}
TEST(SlateLayout, GridWrapCanvasAndOverlayArrange) {
    auto Grid = std::make_shared<SGridPanel>(); auto A = Fixed(40, 20), B = Fixed(60, 30);
    EXPECT_FALSE(Grid->AddSlot(FSlot{.Widget = A, .Row = -1}));
    Grid->AddSlot(FSlot{.Widget = A}); Grid->AddSlot(FSlot{.Widget = B, .Row = 1, .Column = 1});
    Layout(Grid, 200, 100); EXPECT_EQ(B->GetGeometry().Bounds, (FRect{80, 40, 120, 60}));
    auto Wrap = std::make_shared<SWrapBox>(); Wrap->SetWrapWidth(100);
    auto C = Fixed(60, 20), D = Fixed(60, 30); Wrap->AddSlot(FSlot{.Widget = C}); Wrap->AddSlot(FSlot{.Widget = D});
    Layout(Wrap, 100, 100); EXPECT_EQ(Wrap->GetDesiredSize(), (FVector2{60, 50})); EXPECT_EQ(D->GetGeometry().Bounds.Y, 20);
    auto Canvas = std::make_shared<SCanvas>(); auto E = Fixed(10, 10); Canvas->AddSlot(FSlot{.Widget = E, .Position = {12, 15}, .Size = {40, 30}});
    Layout(Canvas); EXPECT_EQ(E->GetGeometry().Bounds, (FRect{12, 15, 40, 30}));
    auto Overlay = std::make_shared<SOverlay>(); auto F = Fixed(10, 10); Overlay->AddSlot(FSlot{.Widget = F, .Horizontal = EAlignment::End, .Vertical = EAlignment::Center});
    Layout(Overlay, 100, 80); EXPECT_EQ(F->GetGeometry().Bounds, (FRect{90, 35, 10, 10}));
}
TEST(SlateLayout, ScrollClampsAndClipsDescendants) {
    auto Scroll = std::make_shared<SScrollBox>(); auto Child = Fixed(100, 1000); Scroll->SetContent(Child); Layout(Scroll, 100, 100);
    Scroll->SetScrollOffset(2000); Layout(Scroll, 100, 100);
    EXPECT_EQ(Scroll->GetScrollOffset(), 900); EXPECT_EQ(Child->GetGeometry().Bounds.Y, -900); EXPECT_EQ(Child->GetGeometry().Clip, (FRect{0, 0, 100, 100}));
    Scroll->SetScrollOffset(-1); EXPECT_EQ(Scroll->GetScrollOffset(), 0);
}
TEST(SlateEvents, TunnelThenBubbleAndReversePaintHitOrder) {
    std::vector<std::string> Trace;
    auto Root = std::make_shared<SRouteProbe>(), Child = std::make_shared<SRouteProbe>();
    Root->Trace = Child->Trace = &Trace; Root->Name = "R"; Child->Name = "C"; Root->SetContent(Child); Layout(Root);
    FSlateApplication App; App.SetRoot(Root); App.RouteEvent(Pointer(EEventType::PointerDown, 10, 10));
    EXPECT_EQ(Trace, (std::vector<std::string>{"TR", "TC", "BC", "BR"}));
    auto Overlay = std::make_shared<SOverlay>(); auto A = Fixed(100, 100), B = Fixed(100, 100);
    Overlay->AddSlot(FSlot{.Widget = A}); Overlay->AddSlot(FSlot{.Widget = B}); Layout(Overlay); App.SetRoot(Overlay);
    EXPECT_EQ(App.HitTest({10, 10}).back(), B); B->SetVisibility(EVisibility::HitTestInvisible); EXPECT_EQ(App.HitTest({10, 10}).back(), A);
}
TEST(SlateEvents, CaptureOutsideReleaseCancelAndDetachedTargets) {
    int Clicks = 0; FWidget Button = SNew(SButton).Text(std::string("OK")).OnClicked([&] { ++Clicks; });
    auto Root = std::make_shared<SBox>(); Root->SetContent(Button); Layout(Root, 100, 50); FSlateApplication App; App.SetRoot(Root);
    App.RouteEvent(Pointer(EEventType::PointerDown, 5, 5)); EXPECT_EQ(App.GetCapture(), Button);
    App.RouteEvent(Pointer(EEventType::PointerUp, 200, 200)); EXPECT_EQ(Clicks, 0); EXPECT_FALSE(App.GetCapture());
    App.RouteEvent(Pointer(EEventType::PointerDown, 5, 5)); App.CancelInput(); App.RouteEvent(Pointer(EEventType::PointerUp, 5, 5)); EXPECT_EQ(Clicks, 0);
    App.RouteEvent(Pointer(EEventType::PointerDown, 5, 5)); Root->SetContent({});
    App.RouteEvent(Pointer(EEventType::PointerUp, 5, 5)); EXPECT_EQ(Clicks, 0); EXPECT_FALSE(App.GetCapture()); EXPECT_FALSE(App.GetFocus());
}
TEST(SlateEvents, FocusTabReverseAndDisabledAncestors) {
    auto Root = std::make_shared<SVerticalBox>(); auto A = std::make_shared<SButton>(), B = std::make_shared<SButton>();
    Root->AddSlot(FSlot{.Widget = A}); Root->AddSlot(FSlot{.Widget = B}); Layout(Root);
    FSlateApplication App; App.SetRoot(Root); App.RouteEvent(Key(EKey::Tab)); EXPECT_EQ(App.GetFocus(), A);
    App.RouteEvent(Key(EKey::Tab)); EXPECT_EQ(App.GetFocus(), B); App.RouteEvent(Key(EKey::Tab, true)); EXPECT_EQ(App.GetFocus(), A);
    Root->SetEnabled(false); EXPECT_FALSE(App.RouteEvent(Pointer(EEventType::PointerDown, 5, 5))); EXPECT_FALSE(App.GetFocus());
}
TEST(SlateEvents, ScrollGestureCancelsPressedChildAndPopupEscapesAnchorClip) {
    int Clicks = 0;
    auto Scroll = std::make_shared<SScrollBox>(); auto Content = std::make_shared<SVerticalBox>();
    auto Button = SNew(SButton).Text(std::string("BUTTON")).OnClicked([&] { ++Clicks; }).Build();
    Content->AddSlot(FSlot{.Widget = Button}); Content->AddSlot(FSlot{.Widget = Fixed(100, 1000)}); Scroll->SetContent(Content);
    FSlateApplication App; App.SetRoot(Scroll); FDrawList Draw; App.Frame({100, 100}, 0, Draw);
    App.RouteEvent(Pointer(EEventType::PointerDown, 10, 20)); EXPECT_EQ(App.GetCapture(), Button);
    App.RouteEvent(Pointer(EEventType::PointerMove, 10, 5)); EXPECT_EQ(App.GetCapture(), Scroll);
    App.RouteEvent(Pointer(EEventType::PointerUp, 10, 5)); EXPECT_EQ(Clicks, 0); EXPECT_GT(Scroll->GetScrollOffset(), 0);
    auto Main = std::make_shared<SVerticalBox>(); auto Combo = std::make_shared<SComboBox>(); Combo->SetOptions({"ONE", "TWO"});
    Main->AddSlot(FSlot{.Widget = Combo}); Main->AddSlot(FSlot{.Widget = Fixed(100, 100)}); App.SetRoot(Main);
    Combo->SetOpen(true); App.Frame({300, 300}, 0, Draw);
    const auto Anchor = Combo->GetGeometry().Bounds, Popup = Combo->GetPopup()->GetGeometry().Bounds;
    EXPECT_GT(Anchor.H, 0); EXPECT_GT(Popup.H, Anchor.H);
    const FVector2 PopupPoint{Popup.X + 20, Popup.Y + Popup.H * .25f};
    EXPECT_FALSE(Anchor.Contains(PopupPoint));
    const auto PopupPath = App.HitTest(PopupPoint);
    EXPECT_NE(std::find(PopupPath.begin(), PopupPath.end(), Combo->GetPopup()), PopupPath.end());
    App.RouteEvent(Pointer(EEventType::PointerDown, 290, 290)); EXPECT_FALSE(Combo->IsOpen());
}
TEST(SlateEvents, KeyboardFocusRevealsOffscreenControl) {
    auto Scroll = std::make_shared<SScrollBox>(); auto Box = std::make_shared<SVerticalBox>();
    auto A = std::make_shared<SButton>(), B = std::make_shared<SButton>();
    Box->AddSlot(FSlot{.Widget = A}); Box->AddSlot(FSlot{.Widget = Fixed(100, 500)}); Box->AddSlot(FSlot{.Widget = B}); Scroll->SetContent(Box);
    FSlateApplication App; App.SetRoot(Scroll); FDrawList Draw; App.Frame({200, 100}, 0, Draw);
    App.RouteEvent(Key(EKey::Tab)); App.RouteEvent(Key(EKey::Tab)); App.Frame({200, 100}, 0, Draw);
    EXPECT_EQ(App.GetFocus(), B); EXPECT_GT(Scroll->GetScrollOffset(), 400);
    EXPECT_TRUE(B->GetGeometry().Clip.Contains({B->GetGeometry().Bounds.X + 5, B->GetGeometry().Bounds.Y + 5}));
}
TEST(SlateEvents, DragDropEnterOverLeaveAndPayload) {
    auto Root = std::make_shared<SHorizontalBox>(); auto A = Fixed(100, 100), B = Fixed(100, 100);
    Root->AddSlot(FSlot{.Widget = A}); Root->AddSlot(FSlot{.Widget = B}); Layout(Root, 200, 100);
    std::vector<EEventType> Events; std::string Payload;
    B->EventHandler = [&](const FUIEvent& E) { Events.push_back(E.Type); if (E.Type == EEventType::Drop) Payload = E.Drag->Payload; return FReply::Handled(); };
    FSlateApplication App; App.SetRoot(Root); App.BeginDrag(std::make_shared<FDragDropOperation>(FDragDropOperation{"test", "payload"}));
    App.RouteEvent(Pointer(EEventType::PointerMove, 150, 50)); App.RouteEvent(Pointer(EEventType::PointerUp, 150, 50));
    EXPECT_EQ(Payload, "payload"); EXPECT_EQ(Events, (std::vector<EEventType>{EEventType::DragEnter, EEventType::DragOver, EEventType::Drop})); EXPECT_FALSE(App.GetCapture());
}
TEST(SlateControls, ButtonCheckboxSliderAndSplitterInteractions) {
    auto Check = std::make_shared<SCheckBox>(); Layout(Check); Check->OnEvent(Key(EKey::Space)); EXPECT_TRUE(Check->IsChecked());
    auto Slider = std::make_shared<SSlider>(); Layout(Slider, 100, 40); Slider->OnEvent(Pointer(EEventType::PointerDown, 30, 10));
    EXPECT_FLOAT_EQ(Slider->GetValue(), 0.3f); Slider->OnEvent(Pointer(EEventType::PointerMove, 1000, 10)); EXPECT_EQ(Slider->GetValue(), 1);
    auto Splitter = std::make_shared<SSplitter>(); Splitter->AddSlot(FSlot{.Widget = Fixed(20, 20)}); Splitter->AddSlot(FSlot{.Widget = Fixed(20, 20)}); Layout(Splitter, 208, 100);
    EXPECT_TRUE(Splitter->OnPreviewEvent(Pointer(EEventType::PointerDown, 102, 20)).bCapture);
    Splitter->OnEvent(Pointer(EEventType::PointerMove, 150, 20)); EXPECT_FLOAT_EQ(Splitter->GetRatio(), 0.75f);
}
TEST(SlateControls, Utf8SelectionDeletionCompositionAndCommit) {
    auto Edit = std::make_shared<SEditableTextBox>(); Edit->SetText(std::string("A\xf0\x9f\x98\x80"));
    Edit->OnEvent(Key(EKey::Backspace)); EXPECT_EQ(Edit->GetText(), "A");
    Edit->SetComposition("abc", 3, 3); Edit->SetComposition("xyz", 3, 3); EXPECT_EQ(Edit->GetText(), "Axyz");
    FUIEvent E; E.Type = EEventType::Text; E.Text = "Z"; Edit->OnEvent(E); EXPECT_EQ(Edit->GetText(), "AZ");
    Edit->SetSelection(0, 1); E.Text = "B"; Edit->OnEvent(E); EXPECT_EQ(Edit->GetText(), "BZ");
    std::string Commit; Edit->OnCommitted = [&](const auto& V) { Commit = V; }; Edit->OnEvent(Key(EKey::Enter)); EXPECT_EQ(Commit, "BZ");
    auto Spin = std::make_shared<SSpinBox>(); Spin->SetRange(-5, 5, 0.5f); Spin->SetValue(50); EXPECT_EQ(Spin->GetValue(), 5);
    Spin->OnEvent(Key(EKey::Down)); EXPECT_EQ(Spin->GetValue(), 4.5f); Spin->SetText(std::string("nan")); Spin->OnEvent(Key(EKey::Enter)); EXPECT_EQ(Spin->GetValue(), 4.5f);
}
TEST(SlateControls, ImeSnapshotsReplaceRatherThanAppendAndPreserveSelection) {
    auto Edit = std::make_shared<SEditableTextBox>(); Edit->SetText(std::string("OLD"));
    FUIEvent E; E.Type = EEventType::Text; E.bTextSnapshot = true; E.Text = "A\xf0\x9f\x98\x80";
    E.SelectionStart = 1; E.SelectionEnd = 5; E.CompositionStart = 1; E.CompositionEnd = 5;
    Edit->OnEvent(E); EXPECT_EQ(Edit->GetText(), E.Text);
    E.Text = "ABC"; E.SelectionStart = E.SelectionEnd = 3; E.CompositionStart = E.CompositionEnd = -1;
    Edit->OnEvent(E); Edit->OnEvent(Key(EKey::Backspace)); EXPECT_EQ(Edit->GetText(), "AB");
}
TEST(SlateControls, ComboMenuExpandableSearchAndPicker) {
    auto Combo = std::make_shared<SComboBox>(); Combo->SetOptions({"A", "B"}); Combo->SetSelectedIndex(1); EXPECT_EQ(Combo->GetSelectedIndex(), 1);
    Combo->SetOpen(true); EXPECT_TRUE(Combo->IsOpen()); Combo->OnEvent(Key(EKey::Escape)); EXPECT_FALSE(Combo->IsOpen());
    auto Expand = std::make_shared<SExpandableArea>(); auto Body = Fixed(100, 100); Expand->Initialize("HEADER", Body); Expand->SetExpanded(false); EXPECT_EQ(Body->GetVisibility(), EVisibility::Collapsed);
    auto Search = std::make_shared<SSearchBox>(); Search->SetText(std::string("query")); Search->OnEvent(Key(EKey::Escape)); EXPECT_TRUE(Search->GetText().empty());
    auto Picker = std::make_shared<SColorPicker>(); Picker->Initialize(); auto Slider = std::static_pointer_cast<SSlider>(Picker->GetChildren()[1]); Slider->SetValue(0.2f); EXPECT_FLOAT_EQ(Picker->GetColor().R, 0.2f);
}
TEST(SlateVirtualization, FiveThousandRowsHaveBoundedWidgetsAndRecycle) {
    auto View = std::make_shared<SListView>(); std::vector<FListItem> Items;
    for (std::uint64_t I = 0; I < 5000; ++I) Items.push_back({I, std::to_string(I), 0, false, false});
    View->SetItems(std::move(Items)); View->SetRowHeight(30); Layout(View, 300, 300);
    EXPECT_LE(View->GetLiveRowCount(), 12u); const auto Created = View->GetCreatedRowCount();
    for (int I = 1; I < 300; ++I) { View->SetScrollOffset(static_cast<float>(I) * 300); Layout(View, 300, 300); }
    EXPECT_EQ(View->GetCreatedRowCount(), Created); EXPECT_LE(View->GetLiveRowCount(), 12u);
    View->SetScrollOffset(1.0e9f); Layout(View, 300, 300); EXPECT_EQ(View->GetFirstVisibleIndex(), 4990u);
    View->OnEvent(Key(EKey::End)); EXPECT_EQ(View->GetSelectedId(), 4999u);
}
TEST(SlateVirtualization, TreeExpansionSelectionRejectsCyclesAndInvalidModels) {
    auto Tree = std::make_shared<STreeView>();
    EXPECT_TRUE(Tree->SetTree({{1, "root", {2}}, {2, "child", {}}}, {1})); EXPECT_EQ(Tree->GetItemCount(), 1u);
    Tree->SetExpanded(1, true); EXPECT_EQ(Tree->GetItemCount(), 2u);
    EXPECT_FALSE(Tree->SetTree({{1, "cycle", {1}}}, {1})); EXPECT_EQ(Tree->GetItemCount(), 2u);
    EXPECT_FALSE(Tree->SetTree({{1, "missing", {2}}}, {1}));
    EXPECT_FALSE(Tree->SetTree({{1, "duplicate", {}}, {1, "duplicate", {}}}, {1}));
    Layout(Tree, 200, 100); Tree->OnEvent(Key(EKey::Home)); Tree->OnEvent(Key(EKey::Left)); EXPECT_EQ(Tree->GetItemCount(), 1u);
}
TEST(SlateVirtualization, TileColumnsAndViewportResize) {
    auto Tiles = std::make_shared<STileView>(); std::vector<FListItem> Items;
    for (std::uint64_t I = 0; I < 100; ++I) Items.push_back({I, "tile", 0, false, false});
    Tiles->SetItems(std::move(Items)); Tiles->SetTileWidth(100); Tiles->SetRowHeight(50); Layout(Tiles, 300, 100);
    EXPECT_EQ(Tiles->GetChildren()[1]->GetGeometry().Bounds.X, 100); EXPECT_LE(Tiles->GetLiveRowCount(), 12u);
    Layout(Tiles, 100, 100); EXPECT_EQ(Tiles->GetChildren()[1]->GetGeometry().Bounds.Y, 50); EXPECT_LE(Tiles->GetLiveRowCount(), 4u);
}
TEST(SlateCommands, ShortcutsEnabledStateAndBuilders) {
    int Count = 0; bool bEnabled = false; auto Commands = std::make_shared<FUICommandList>();
    EXPECT_TRUE(Commands->Register({"Run", "RUN", {EKey::Enter, false, true, false}, [&] { ++Count; }, [&] { return bEnabled; }, {}}));
    EXPECT_FALSE(Commands->Register({"Run", "duplicate", {}, {}, {}, {}}));
    FUIEvent E = Key(EKey::Enter); E.bControl = true; EXPECT_FALSE(Commands->Process(E)); bEnabled = true; EXPECT_TRUE(Commands->Process(E)); EXPECT_EQ(Count, 1);
    FMenuBuilder Menu(Commands); Menu.AddMenuEntry("Run"); EXPECT_EQ(Menu.Build()->GetChildren().size(), 1u);
    FToolBarBuilder Toolbar(Commands); Toolbar.AddToolBarButton("Run"); EXPECT_EQ(Toolbar.Build()->GetChildren().size(), 1u);
}
TEST(SlateCommands, PredicatesMayRegisterCommandsWithoutInvalidatingExecution) {
    auto Commands = std::make_shared<FUICommandList>(); int Count = 0;
    Commands->Register({"Run", "RUN", {}, [&] { ++Count; }, [Weak = std::weak_ptr<FUICommandList>(Commands)] {
        const auto List = Weak.lock();
        for (int I = 0; I < 100; ++I) List->Register({"Added" + std::to_string(I), "ADDED", {}, {}, {}, {}});
        return true;
    }, {}});
    EXPECT_TRUE(Commands->Execute("Run")); EXPECT_EQ(Count, 1);
}
TEST(SlateAnimation, CurvesPauseLoopAndCompletion) {
    FCurveSequence Sequence; const auto Curve = Sequence.AddCurve(0.5, 1, ECurveEase::InOut);
    Sequence.Play(); Sequence.Tick(1); EXPECT_FLOAT_EQ(Curve.Evaluate(Sequence.GetTime()), 0.5f);
    Sequence.Pause(); Sequence.Tick(1); EXPECT_EQ(Sequence.GetTime(), 1);
    Sequence.Play(); Sequence.Tick(5); EXPECT_FALSE(Sequence.IsPlaying()); EXPECT_EQ(Sequence.GetTime(), 1.5);
    Sequence.Play(true); Sequence.Tick(2); EXPECT_DOUBLE_EQ(Sequence.GetTime(), 0.5); EXPECT_TRUE(Sequence.IsPlaying());
}
TEST(SlateGallery, EveryRequiredWidgetAndFiveThousandRowFrameBudget) {
    FWidgetGallery Gallery; FDrawList Draw; Gallery.Frame({800, 480}, 1.0 / 60, Draw);
    EXPECT_EQ(Gallery.GetTree()->GetItemCount(), 5000u); EXPECT_FALSE(Draw.empty());
    std::set<std::string> Present; Names(Gallery.GetApplication().GetRoot(), Present);
    const char* Required[] = {"SCompoundWidget", "SBox", "SBorder", "SHorizontalBox", "SVerticalBox", "SOverlay", "SGridPanel", "SScrollBox", "SSplitter", "SWrapBox", "SCanvas", "STextBlock", "SImage", "SButton", "SCheckBox", "SSlider", "SSpinBox", "SEditableTextBox", "SComboBox", "SComboButton", "SMenuAnchor", "SListView", "STreeView", "STileView", "SSearchBox", "SColorPicker", "SToolTip", "SExpandableArea", "SProgressBar"};
    for (const auto* Name : Required) EXPECT_TRUE(Present.contains(Name)) << Name;
    std::vector<double> Times;
    for (int I = 0; I < 600; ++I) {
        Gallery.GetTree()->SetScrollOffset(static_cast<float>(I) * 240);
        const auto Start = std::chrono::steady_clock::now(); Gallery.Frame({800, 480}, 1.0 / 60, Draw);
        Times.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Start).count());
        EXPECT_LE(Gallery.GetTree()->GetLiveRowCount(), 14u);
    }
    std::sort(Times.begin(), Times.end());
    std::cout << "LSlate host gallery CPU frame p95=" << Times[570] << "ms max=" << Times.back() << "ms; phone/GPU budget requires device run\n";
    EXPECT_LT(Times[570], 1000.0 / 60);
}
