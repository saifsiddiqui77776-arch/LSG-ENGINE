#include "Gallery.h"
#include "SlateStyle.h"
#include "SlateIcons.h"

namespace LSG::Slate {
namespace {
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
    Main->AddSlot(FSlot{.Widget = Label("English: The quick brown fox · AV fi")});
    Main->AddSlot(FSlot{.Widget = Label("中文：场景编辑器 · 欢迎使用")});
    Main->AddSlot(FSlot{.Widget = Label("العربية: مرحباً بالعالم · LSG 123")});
    Main->AddSlot(FSlot{.Widget = Label("हिन्दी: नमस्ते दुनिया")});
    Status = Label("Drag the tree · 5,000 rows"); Main->AddSlot(FSlot{.Widget = Status});
    auto Commands = std::make_shared<FUICommandList>();
    Commands->Register({"Reset", "RESET TREE", {EKey::Home, false, true, false}, [this] { Tree->SetScrollOffset(0); }, {}, {}});
    Commands->Register({"End", "LAST ROW", {EKey::End, false, true, false}, [this] { Tree->SetScrollOffset(1.0e9f); }, {}, {}});
    Application.SetCommands(Commands);
    FToolBarBuilder Toolbar(Commands); Toolbar.AddToolBarButton("Reset"); Toolbar.AddToolBarButton("End");
    Main->AddSlot(FSlot{.Widget = Toolbar.Build()});
    auto Icons = std::make_shared<SHorizontalBox>();
    for (const auto& Name : FSlateIcons::Names()) { auto Icon = std::make_shared<SImage>(); Icon->SetImage(Name, {20, 20}); Icons->AddSlot(FSlot{.Widget = Icon, .Padding = FMargin(4)}); }
    Main->AddSlot(FSlot{.Widget = Icons});
    auto Splitter = std::make_shared<SSplitter>(); Splitter->SetRatio(0.52f); Main->AddSlot(FSlot{.Widget = Splitter, .Fill = 1});
    auto Samples = std::make_shared<SVerticalBox>();
    auto Scroll = std::make_shared<SScrollBox>(); Scroll->SetContent(Samples); Splitter->AddSlot(FSlot{.Widget = Scroll});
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
    Animation.Tick(Delta); Progress->SetValue(Curve.Evaluate(Animation.GetTime())); Application.Frame(Size, Delta, Out);
}
} // namespace LSG::Slate
