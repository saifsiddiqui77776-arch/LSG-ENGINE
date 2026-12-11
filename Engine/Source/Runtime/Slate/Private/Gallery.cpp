#include "Gallery.h"
#include "SlateStyle.h"
#include "SlateIcons.h"

namespace LSG::Slate {
namespace {
class SRenderingSamples : public SWidget {
public:
    std::string GetTypeName() const override { return "SRenderingSamples"; }
protected:
    FVector2 ComputeDesiredSize() override { return {280, 140}; }
    void OnPaint(FDrawList& Out) const override {
        const auto B = Geometry.Bounds;
        FDrawElement Shadow; Shadow.Type = EDrawType::Shadow; Shadow.Bounds = {B.X + 10, B.Y + 10, 100, 64}; Shadow.Clip = Geometry.Clip; Shadow.Color = {0, 0, 0, .6f}; Shadow.Radius = 8; Shadow.BorderWidth = 8; Out.push_back(Shadow);
        auto Gradient = Shadow; Gradient.Type = EDrawType::Rect; Gradient.Bounds = {B.X + 8, B.Y + 4, 100, 60}; Gradient.Color = {.1f, .35f, .65f, 1}; Gradient.EndColor = {.05f, .12f, .2f, 1}; Gradient.BorderWidth = 0; Out.push_back(Gradient);
        Gradient.Color = FSlateStyleSet::Get().Color("accent"); Gradient.EndColor = {}; Gradient.BorderWidth = 1; Out.push_back(Gradient);
        auto Rotated = Gradient; Rotated.Bounds = {B.X + 132, B.Y + 12, 48, 48}; Rotated.Rotation = .35f; Rotated.BorderWidth = 0; Rotated.Color = FSlateStyleSet::Get().Color("warning"); Out.push_back(Rotated);
        auto Nine = Gradient; Nine.Type = EDrawType::NineSlice; Nine.Bounds = {B.X + 200, B.Y + 8, 60, 56}; Nine.Slice = FMargin(8); Nine.Color = {1, 1, 1, 1}; Nine.UV = {0, 0, 16.0f / 256, 16.0f / 256}; Out.push_back(Nine);
        FDrawElement Wire; Wire.Type = EDrawType::Spline; Wire.Bounds = {B.X + 12, B.Y + 100, 0, 0}; Wire.Control1 = {B.X + 130, B.Y + 60}; Wire.Control2 = {B.X + 90, B.Y + 140}; Wire.End = {B.X + 265, B.Y + 96}; Wire.BorderWidth = 2; Wire.Color = FSlateStyleSet::Get().Color("axisY"); Wire.Clip = Geometry.Clip; Out.push_back(Wire);
    }
};
std::shared_ptr<STextBlock> Label(std::string Text) {
    auto Widget = std::make_shared<STextBlock>(); Widget->SetText(std::move(Text)); return Widget;
}
std::shared_ptr<SBorder> Card(std::string Text) {
    auto Border = std::make_shared<SBorder>(); Border->SetPadding(FMargin(8)); Border->SetContent(Label(std::move(Text))); return Border;
}
void Example(const std::shared_ptr<SVerticalBox>& Box, const std::string& Name, FWidget Widget) {
    Box->AddSlot(FSlot{.Widget = Label(Name), .Padding = FMargin(4, 12, 4, 2)});
    Box->AddSlot(FSlot{.Widget = std::move(Widget), .Padding = FMargin(4)});
}
}
FWidgetGallery::FWidgetGallery() {
    auto Root = std::make_shared<SBorder>(); Root->SetPadding(FMargin(8)); Root->SetColor(FSlateStyleSet::Get().Color("window"));
    auto Main = std::make_shared<SVerticalBox>(); Root->SetContent(Main);
    Main->AddSlot(FSlot{.Widget = Label("LSlate · Rendering, theme & text")});
    const auto LanguageSamples = [] {
        auto Box = std::make_shared<SVerticalBox>();
        for (const auto* Sample : {"English: The quick brown fox · AV fi", "中文：场景编辑器 · 欢迎使用", "العربية: مرحباً بالعالم · LSG 123", "हिन्दी: नमस्ते दुनिया"}) Box->AddSlot(FSlot{.Widget = Label(Sample)});
        return Box;
    };
    Languages = LanguageSamples(); Main->AddSlot(FSlot{.Widget = Languages});
    Status = Label("Drag the tree · 5,000 rows"); Main->AddSlot(FSlot{.Widget = Status});
    auto Commands = std::make_shared<FUICommandList>();
    Commands->Register({"Reset", "RESET TREE", {EKey::Home, false, true, false}, [this] { Tree->SetScrollOffset(0); }, {}, {}});
    Commands->Register({"End", "LAST ROW", {EKey::End, false, true, false}, [this] { Tree->SetScrollOffset(1.0e9f); }, {}, {}});
    Application.SetCommands(Commands);
    FToolBarBuilder Toolbar(Commands); Toolbar.AddToolBarButton("Reset"); Toolbar.AddToolBarButton("End");
    CommandBar = Toolbar.Build(); Main->AddSlot(FSlot{.Widget = CommandBar});
    auto Settings = std::make_shared<SHorizontalBox>();
    DensityButton = SNew(SButton).Text(std::string("Compact / Touch")).OnClicked([] {
        auto& Style = FSlateStyleSet::Get(); Style.SetDensity(Style.GetDensity() == ESlateDensity::Touch ? ESlateDensity::Compact : ESlateDensity::Touch);
    }).Build();
    Settings->AddSlot(FSlot{.Widget = DensityButton, .Padding = FMargin(2)});
    ScaleButton = SNew(SButton).Text(std::string("Scale 100 / 150 / 200%")).OnClicked([] {
        auto& Style = FSlateStyleSet::Get(); Style.SetScale(Style.GetScale() >= 2 ? 1 : Style.GetScale() + .5f);
    }).Build();
    Settings->AddSlot(FSlot{.Widget = ScaleButton, .Padding = FMargin(2)});
    Main->AddSlot(FSlot{.Widget = Settings});
    auto Icons = std::make_shared<SHorizontalBox>();
    for (const auto& Name : FSlateIcons::Names()) { auto Icon = std::make_shared<SImage>(); Icon->SetImage(Name, {20, 20}); Icons->AddSlot(FSlot{.Widget = Icon, .Padding = FMargin(4)}); }
    Main->AddSlot(FSlot{.Widget = Icons});
    IconRow = Icons;
    auto Splitter = std::make_shared<SSplitter>(); Splitter->SetRatio(0.52f); Main->AddSlot(FSlot{.Widget = Splitter, .Fill = 1});
    auto Samples = std::make_shared<SVerticalBox>();
    auto Scroll = std::make_shared<SScrollBox>(); Scroll->SetContent(Samples); Splitter->AddSlot(FSlot{.Widget = Scroll});
    SmallLanguages = LanguageSamples(); Samples->AddSlot(FSlot{.Widget = SmallLanguages});
    Example(Samples, "Brushes · rounded borders · gradient · shadow · rotation · spline", std::make_shared<SRenderingSamples>());
    Tree = std::make_shared<STreeView>(); Tree->SetRowHeight(32); Splitter->AddSlot(FSlot{.Widget = Tree});
    std::vector<FTreeItem> Nodes; std::vector<std::uint64_t> Roots;
    for (std::uint64_t Group = 0; Group < 50; ++Group) {
        const auto Id = Group * 100; Roots.push_back(Id);
        FTreeItem Parent{Id, "GROUP " + std::to_string(Group), {}};
        for (std::uint64_t Child = 1; Child < 100; ++Child) {
            Parent.Children.push_back(Id + Child); Nodes.push_back({Id + Child, "ROW " + std::to_string(Id + Child), {}});
        }
        Nodes.push_back(std::move(Parent));
    }
    check(Tree->SetTree(std::move(Nodes), Roots));
    for (auto Id : Roots) Tree->SetExpanded(Id, true);
    Tree->OnSelectionChanged = [this](std::uint64_t Id) { Status->SetText("SELECTED ROW " + std::to_string(Id)); };
    Example(Samples, "STEXTBLOCK - BOUND ATTRIBUTE", SNew(STextBlock).Text(TAttribute<std::string>(std::function<std::string()>([this] { return "BUTTON CLICKS " + std::to_string(ClickCount); }))).Build());
    auto Image = std::make_shared<SImage>(); Image->SetImage("LSG.Checker", {64, 48}); Example(Samples, "SIMAGE", Image);
    Example(Samples, "SBUTTON", SNew(SButton).Text(std::string("CLICK ME")).OnClicked([this] { ++ClickCount; }).Build());
    auto Check = std::make_shared<SCheckBox>(); Check->SetText(std::string("CHECK ME")); Example(Samples, "SCHECKBOX", Check);
    auto Slider = std::make_shared<SSlider>(); Slider->SetValue(0.5f); Example(Samples, "SSLIDER", Slider);
    auto Spin = std::make_shared<SSpinBox>(); Spin->SetValue(42); Example(Samples, "SSPINBOX - UP DOWN", Spin);
    auto Edit = std::make_shared<SEditableTextBox>(); Edit->SetText(std::string("EDIT TEXT")); Example(Samples, "SEDITABLETEXTBOX", Edit);
    auto Search = std::make_shared<SSearchBox>(); Search->SetText(std::string("SEARCH")); Example(Samples, "SSEARCHBOX - ESC CLEARS", Search);
    auto Combo = std::make_shared<SComboBox>(); Combo->SetOptions({"FIRST", "SECOND", "THIRD"}); Example(Samples, "SCOMBOBOX", Combo);
    FMenuBuilder Menu(Commands); Menu.AddMenuEntry("Reset"); Menu.AddMenuEntry("End");
    auto ComboButton = std::make_shared<SComboButton>(); ComboButton->Initialize("COMMAND MENU", Menu.Build()); Example(Samples, "SCOMBOBUTTON", ComboButton);
    auto Anchor = std::make_shared<SMenuAnchor>();
    auto AnchorButton = std::make_shared<SButton>(); AnchorButton->SetText(std::string("TOGGLE ANCHOR"));
    std::weak_ptr<SMenuAnchor> WeakAnchor = Anchor; AnchorButton->SetOnClicked([WeakAnchor] { if (auto A = WeakAnchor.lock()) A->SetOpen(!A->IsOpen()); });
    Anchor->SetAnchor(AnchorButton); Anchor->SetMenu(Card("ANCHORED CONTENT")); Example(Samples, "SMENUANCHOR", Anchor);
    auto List = std::make_shared<SListView>(); List->SetItems({{1, "LIST ONE", 0, false, false}, {2, "LIST TWO", 0, false, false}, {3, "LIST THREE", 0, false, false}}); Example(Samples, "SLISTVIEW", List);
    auto Tiles = std::make_shared<STileView>(); Tiles->SetRowHeight(48); Tiles->SetItems({{1, "TILE 1", 0, false, false}, {2, "TILE 2", 0, false, false}, {3, "TILE 3", 0, false, false}, {4, "TILE 4", 0, false, false}}); Example(Samples, "STILEVIEW", Tiles);
    auto Picker = std::make_shared<SColorPicker>(); Picker->Initialize(); Example(Samples, "SCOLORPICKER - RGBA", Picker);
    auto Tip = std::make_shared<SToolTip>(); Tip->SetText(std::string("TOOLTIP CONTENT")); Tip->Show(true); Example(Samples, "STOOLTIP", Tip);
    auto Expand = std::make_shared<SExpandableArea>(); Expand->Initialize("EXPAND OR COLLAPSE", Card("EXPANDABLE BODY")); Example(Samples, "SEXPANDABLEAREA", Expand);
    Progress = std::make_shared<SProgressBar>(); Example(Samples, "SPROGRESSBAR - ANIMATED", Progress);
    auto Box = std::make_shared<SBox>(); Box->SetPadding(FMargin(12)); Box->SetContent(Card("BOX AND BORDER")); Example(Samples, "SBOX - SBORDER", Box);
    auto Compound = std::make_shared<SCompoundWidget>(); Compound->SetContent(Card("COMPOUND CHILD")); Example(Samples, "SCOMPOUNDWIDGET", Compound);
    auto Horizontal = std::make_shared<SHorizontalBox>(); Horizontal->AddSlot(FSlot{.Widget = Card("LEFT"), .Fill = 1}); Horizontal->AddSlot(FSlot{.Widget = Card("RIGHT"), .Fill = 1}); Example(Samples, "SHORIZONTALBOX - SVERTICALBOX", Horizontal);
    auto Overlay = std::make_shared<SOverlay>(); Overlay->AddSlot(FSlot{.Widget = Card("OVERLAY BACK")}); Overlay->AddSlot(FSlot{.Widget = Label("FRONT"), .Horizontal = EAlignment::End}); Example(Samples, "SOVERLAY", Overlay);
    auto Grid = std::make_shared<SGridPanel>();
    for (int R = 0; R < 2; ++R) for (int C = 0; C < 2; ++C) Grid->AddSlot(FSlot{.Widget = Card(std::to_string(R) + ":" + std::to_string(C)), .Row = R, .Column = C});
    Example(Samples, "SGRIDPANEL", Grid);
    auto Wrap = std::make_shared<SWrapBox>();
    for (int I = 0; I < 8; ++I) Wrap->AddSlot(FSlot{.Widget = Card("WRAP " + std::to_string(I)), .Padding = FMargin(2)});
    Example(Samples, "SWRAPBOX", Wrap);
    auto Canvas = std::make_shared<SCanvas>(); Canvas->AddSlot(FSlot{.Widget = Card("CANVAS"), .Position = {20, 12}, .Size = {180, 60}}); Example(Samples, "SCANVAS", Canvas);
    Example(Samples, "SSCROLLBOX - SSPLITTER - STREEVIEW", Label("DRAG THE DIVIDER OR THE 5000 ROW TREE"));
    auto DragSource = Card("DRAG THIS CARD");
    DragSource->EventHandler = [this](const FUIEvent& E) {
        if (E.Type != EEventType::PointerDown) return FReply{};
        Application.BeginDrag(std::make_shared<FDragDropOperation>(FDragDropOperation{"Gallery", "LSG CARD"}));
        return FReply::Handled().CapturePointer();
    };
    auto DropTarget = Card("DROP HERE"); std::weak_ptr<SBorder> WeakDrop = DropTarget;
    DropTarget->EventHandler = [WeakDrop](const FUIEvent& E) {
        if (E.Type == EEventType::Drop && E.Drag && E.Drag->Type == "Gallery") {
            if (auto Target = WeakDrop.lock()) Target->SetContent(Label("DROPPED " + E.Drag->Payload));
            return FReply::Handled();
        }
        return FReply{};
    };
    Example(Samples, "DRAG AND DROP", DragSource); Samples->AddSlot(FSlot{.Widget = DropTarget, .Padding = FMargin(4)});
    Curve = Animation.AddCurve(0, 3, ECurveEase::InOut); Animation.Play(true);
    Application.SetRoot(Root);
}
void FWidgetGallery::Frame(FVector2 Size, double Delta, FDrawList& Out) {
    const bool bSmall = Size.Y < 260;
    for (const auto& W : {Languages, IconRow, CommandBar, FWidget(Status)}) W->SetVisibility(bSmall ? EVisibility::Collapsed : EVisibility::Visible);
    SmallLanguages->SetVisibility(bSmall ? EVisibility::Visible : EVisibility::Collapsed);
    Animation.Tick(Delta); Progress->SetValue(Curve.Evaluate(Animation.GetTime())); Application.Frame(Size, Delta, Out);
}
} // namespace LSG::Slate
