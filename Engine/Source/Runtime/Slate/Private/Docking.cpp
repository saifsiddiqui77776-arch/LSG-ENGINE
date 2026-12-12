#include "Docking.h"
#include "Controls.h"

namespace LSG::Slate {
namespace {
constexpr float Bar = 28, Rail = 24, Handle = 6;
enum EChrome { TabHeader, FloatHeader, SplitHorizontal, SplitVertical, SideButton, DrawerButton, CloseButton, ResizeCorner, ContextButton };
class SDockingLayer : public SWidget {
public:
    std::function<void(FDrawList&)> Draw;
protected:
    void OnPaint(FDrawList& Out) const override { if (Draw) Draw(Out); }
};
FRect Fit(FRect B, FRect Area) {
    B.W = std::min(B.W, Area.W); B.H = std::min(B.H, Area.H);
    B.X = std::clamp(B.X, Area.X, Area.X + Area.W - B.W);
    B.Y = std::clamp(B.Y, Area.Y, Area.Y + Area.H - B.H); return B;
}
EDockEdge DropEdge(FVector2 P, FRect B) {
    if (P.Y < B.Y + B.H * .22f) return EDockEdge::Top;
    if (P.Y > B.Y + B.H * .78f) return EDockEdge::Bottom;
    if (P.X < B.X + B.W * .22f) return EDockEdge::Left;
    if (P.X > B.X + B.W * .78f) return EDockEdge::Right;
    return EDockEdge::Center;
}
}
void SDockingWorkspace::Initialize(std::shared_ptr<FTabManager> Value) {
    CheckThread();
    for (const auto& Child : Children) Orphan(Child);
    Children.clear(); Hosts.clear(); Manager = std::move(Value);
    auto Overlay = std::make_shared<SDockingLayer>();
    Overlay->SetVisibility(EVisibility::HitTestInvisible);
    std::weak_ptr<SDockingWorkspace> Weak = std::static_pointer_cast<SDockingWorkspace>(shared_from_this());
    Overlay->Draw = [Weak](FDrawList& Out) { if (auto Workspace = Weak.lock()) Workspace->PaintLayer(Out); };
    Layer = Overlay; check(Adopt(Layer)); SeenRevision = ~0u; PollModel();
}
bool SDockingWorkspace::PollModel() {
    if (!Manager || SeenRevision == Manager->GetRevision()) return false;
    for (const auto& [Id, Definition] : Manager->GetDefinitions()) if (!Hosts.contains(Id)) {
        auto Host = std::make_shared<SBorder>(); Host->SetPadding(FMargin(6)); Host->SetColor(FSlateStyleSet::Get().Color("panel"));
        auto Content = Definition.Spawn(); if (!Content || Content->GetParent()) continue;
        Host->SetContent(Content); check(Adopt(Host)); Hosts[Id] = Host;
    }
    Children.clear();
    for (const auto& [Id, Host] : Hosts) {
        if (Manager->GetLayout().Tabs.at(Id).Placement != ETabPlacement::Floating) Children.push_back(Host);
    }
    for (const auto& Id : Manager->GetLayout().FloatingOrder) if (Hosts.contains(Id)) Children.push_back(Hosts.at(Id));
    Children.push_back(Layer);
    if (ModalContent) Children.push_back(ModalContent);
    if (!OpenPanel.empty()) {
        const auto Placement = Manager->GetLayout().Tabs.at(OpenPanel).Placement;
        if (Placement != ETabPlacement::LeftSide && Placement != ETabPlacement::RightSide && Placement != ETabPlacement::Drawer) OpenPanel.clear();
    }
    SeenRevision = Manager->GetRevision(); Invalidate(); return true;
}
void SDockingWorkspace::PlaceContent(const std::string& Id, FRect B) {
    const auto It = Hosts.find(Id); if (It == Hosts.end()) return;
    B.W = std::max(0.0f, B.W); B.H = std::max(0.0f, B.H);
    It->second->SetVisibility(EVisibility::Visible); It->second->Arrange({B, Geometry.Clip, Geometry.Scale}); ContentBounds[Id] = B;
}
void SDockingWorkspace::ArrangeNode(const FDockNode& Node, FRect B) {
    if (Node.Children.size() == 2) {
        const float Length = std::max(0.0f, (Node.bVertical ? B.H : B.W) - Handle);
        const float First = Length * Node.Ratio;
        FRect A = B, Divider = B, C = B;
        if (Node.bVertical) { A.H = First; Divider.Y += First; Divider.H = Handle; C.Y += First + Handle; C.H = Length - First; }
        else { A.W = First; Divider.X += First; Divider.W = Handle; C.X += First + Handle; C.W = Length - First; }
        Chrome.push_back({Divider, {}, {}, Node.Id, Node.bVertical ? SplitVertical : SplitHorizontal});
        Areas.emplace_back(Node.Id, B); ArrangeNode(Node.Children[0], A); ArrangeNode(Node.Children[1], C); return;
    }
    Areas.emplace_back(Node.Id, B);
    if (Node.Tabs.empty()) return;
    const float Width = B.W / static_cast<float>(Node.Tabs.size());
    for (std::size_t I = 0; I < Node.Tabs.size(); ++I) {
        const auto& Id = Node.Tabs[I]; FRect Header{B.X + static_cast<float>(I) * Width, B.Y, Width, std::min(Bar, B.H)};
        Chrome.push_back({Header, Id, Manager->GetDefinitions().at(Id).Title, Node.Id, TabHeader}); TabBounds[Id] = Header;
        if (Width >= 60) Chrome.push_back({{Header.X + Width - 22, Header.Y, 22, Header.H}, Id, "...", Node.Id, ContextButton});
    }
    PlaceContent(Node.Active, {B.X, B.Y + std::min(Bar, B.H), B.W, std::max(0.0f, B.H - Bar)});
}
void SDockingWorkspace::ArrangeWorkspace() {
    if (!Manager) return;
    PollModel(); Chrome.clear(); Areas.clear(); TabBounds.clear(); ContentBounds.clear();
    const auto B = Geometry.Bounds; const auto& Layout = Manager->GetLayout();
    WindowButton = bEmbedded ? FRect{} : FRect{B.X, B.Y, std::min(84.0f, B.W), std::min(Bar, B.H)};
    const float Top = bEmbedded ? 0 : std::min(Bar, B.H);
    float LeftRail=bEmbedded ? 0 : Rail, RightRail=bEmbedded ? 0 : Rail;
    if (bEmbedded) for (const auto& [Id,Tab] : Layout.Tabs) {
        (void)Id; if (Tab.Placement==ETabPlacement::LeftSide) LeftRail=Rail;
        if (Tab.Placement==ETabPlacement::RightSide) RightRail=Rail;
    }
    FRect Work{B.X + std::min(LeftRail, B.W / 2), B.Y + Top, std::max(0.0f, B.W - LeftRail - RightRail), std::max(0.0f, B.H - Top - (bEmbedded ? 0 : Bar))};
    ArrangeNode(Layout.Root, Work);
    float LeftY = Work.Y, RightY = Work.Y, DrawerX = B.X + Rail;
    for (const auto& [Id, Tab] : Layout.Tabs) {
        if (Tab.Placement == ETabPlacement::LeftSide || Tab.Placement == ETabPlacement::RightSide) {
            const bool bLeft = Tab.Placement == ETabPlacement::LeftSide;
            auto& Y = bLeft ? LeftY : RightY;
            FRect Button{bLeft ? B.X : B.X + B.W - Rail, Y, Rail, 64}; Y += 66;
            Chrome.push_back({Button, Id, Manager->GetDefinitions().at(Id).Title, 0, SideButton}); TabBounds[Id] = Button;
        } else if (Tab.Placement == ETabPlacement::Drawer && !bEmbedded) {
            FRect Button{DrawerX, B.Y + B.H - Bar, std::min(140.0f, std::max(0.0f, B.X + B.W - DrawerX)), Bar}; DrawerX += Button.W + 2;
            Chrome.push_back({Button, Id, Manager->GetDefinitions().at(Id).Title, 0, DrawerButton}); TabBounds[Id] = Button;
        }
    }
    if (!OpenPanel.empty()) {
        const auto Placement = Layout.Tabs.at(OpenPanel).Placement;
        FRect Panel = Work;
        if (Placement == ETabPlacement::Drawer) { Panel.H *= .65f; Panel.Y = Work.Y + Work.H - Panel.H; }
        else { Panel.W *= .72f; if (Placement == ETabPlacement::RightSide) Panel.X = Work.X + Work.W - Panel.W; }
        PlaceContent(OpenPanel, Panel);
        auto Host = Hosts.at(OpenPanel); std::erase(Children, Host);
        auto Before = std::find(Children.begin(), Children.end(), Layer);
        if (!Layout.FloatingOrder.empty()) Before = std::find(Children.begin(), Children.end(), Hosts.at(Layout.FloatingOrder.front()));
        Children.insert(Before, Host);
    }
    for (const auto& Id : Layout.FloatingOrder) {
        auto Bounds = Layout.Tabs.at(Id).Bounds; Bounds.X += B.X; Bounds.Y += B.Y;
        Bounds = Fit(Bounds, {B.X, B.Y + Top, B.W, std::max(0.0f, B.H - Top)});
        const float HeaderHeight = std::min(Bar, Bounds.H);
        FRect Header{Bounds.X, Bounds.Y, Bounds.W, HeaderHeight}; TabBounds[Id] = Header;
        Chrome.push_back({Header, Id, Manager->GetDefinitions().at(Id).Title + "  [floating]", 0, FloatHeader});
        Chrome.push_back({{Header.X + std::max(0.0f, Header.W - 44), Header.Y, 22, Header.H}, Id, "...", 0, ContextButton});
        Chrome.push_back({{Header.X + std::max(0.0f, Header.W - 22), Header.Y, 22, Header.H}, Id, "x", 0, CloseButton});
        Chrome.push_back({{Bounds.X + Bounds.W - 18, Bounds.Y + Bounds.H - 18, 18, 18}, Id, "/", 0, ResizeCorner});
        PlaceContent(Id, {Bounds.X, Bounds.Y + HeaderHeight, Bounds.W, std::max(0.0f, Bounds.H - HeaderHeight)});
    }
    Layer->Arrange(Geometry);
    for (const auto& [Id, Host] : Hosts) if (!ContentBounds.contains(Id)) Host->SetVisibility(EVisibility::Collapsed);
    if (bWindowMenu || !ContextTab.empty()) {
        const auto Count = bWindowMenu ? Manager->GetDefinitions().size() + 3 : 6;
        const auto Anchor = bWindowMenu ? WindowButton : GetTabBounds(ContextTab);
        MenuBounds = Fit({Anchor.X, Anchor.Y + Anchor.H, 206, static_cast<float>(Count) * Bar}, B);
        MenuOffset = std::clamp(MenuOffset, 0.0f, std::max(0.0f, static_cast<float>(Count) * Bar - MenuBounds.H));
    }
    if (ModalContent) {
        ModalBounds = Fit({B.X + B.W * .2f, B.Y + B.H * .15f, B.W * .6f, std::max(80.0f, B.H * .7f)}, B);
        ModalContent->Arrange({ModalBounds.Inset(FMargin(8, Bar + 8, 8, Bar + 8)), Geometry.Clip, Geometry.Scale});
    }
    Layer->Invalidate();
}
void SDockingWorkspace::PaintWorkspace(FDrawList& Out) const {
    AddRect(Out, Geometry.Bounds, FSlateStyleSet::Get().Color("window"));
}
void SDockingWorkspace::PaintLayer(FDrawList& Out) const {
    const auto& Style = FSlateStyleSet::Get();
    if (!bEmbedded) {
        AddRect(Out, WindowButton, Style.Color("header")); AddText(Out, WindowButton.Inset(FMargin(6)), "Window");
        AddText(Out, {WindowButton.X + WindowButton.W + 8, WindowButton.Y + 6, std::max(0.0f, Geometry.Bounds.W - WindowButton.W - 8), Bar}, "LSG | Docking layout");
    }
    for (const auto& Item : Chrome) {
        // Split draw fragments around higher floating windows, preserving painter order.
        std::vector<FRect> Clips{Item.Bounds.Intersect(Geometry.Clip)};
        bool bAboveItem = Item.Tab.empty() || Manager->GetLayout().Tabs.at(Item.Tab).Placement != ETabPlacement::Floating;
        auto Occluders = Manager->GetLayout().FloatingOrder;
        if (!OpenPanel.empty() && Item.Tab != OpenPanel && bAboveItem) Occluders.insert(Occluders.begin(), OpenPanel);
        for (const auto& Id : Occluders) {
            if (Id == Item.Tab) { bAboveItem = true; continue; }
            if (!bAboveItem) continue;
            const auto Header = GetTabBounds(Id), Content = GetContentBounds(Id);
            const FRect Window = Id == OpenPanel ? Content : FRect{Header.X, Header.Y, Header.W, Header.H + Content.H};
            std::vector<FRect> Next;
            for (const auto& Clip : Clips) {
                const auto Overlap = Clip.Intersect(Window);
                if (Overlap.W <= 0 || Overlap.H <= 0) { Next.push_back(Clip); continue; }
                Next.push_back({Clip.X, Clip.Y, Clip.W, std::max(0.0f, Overlap.Y - Clip.Y)});
                Next.push_back({Clip.X, Overlap.Y + Overlap.H, Clip.W, std::max(0.0f, Clip.Y + Clip.H - Overlap.Y - Overlap.H)});
                Next.push_back({Clip.X, Overlap.Y, std::max(0.0f, Overlap.X - Clip.X), Overlap.H});
                Next.push_back({Overlap.X + Overlap.W, Overlap.Y, std::max(0.0f, Clip.X + Clip.W - Overlap.X - Overlap.W), Overlap.H});
            }
            Clips = std::move(Next);
        }
        const auto First = Out.size();
        AddRect(Out, Item.Bounds, Item.Tab == DragTab || Item.Tab == OpenPanel ? Style.Color("accent") : Style.Color("header"));
        if (Item.Kind == TabHeader && ContentBounds.contains(Item.Tab)) AddRect(Out, {Item.Bounds.X, Item.Bounds.Y + Item.Bounds.H - 2, Item.Bounds.W, 2}, Style.Color("accent"));
        if (!Item.Text.empty()) {
            if (Item.Kind == SideButton) {
                AddText(Out, {Item.Bounds.X + Item.Bounds.W / 2 - Item.Bounds.H / 2, Item.Bounds.Y + Item.Bounds.H / 2 - 7, Item.Bounds.H, 14}, Item.Text);
                Out.back().Rotation = -1.57079632679f;
            } else AddText(Out, Item.Bounds.Inset(FMargin(3, 5, 2, 1)), Item.Text);
        }
        const FDrawList Elements(Out.begin() + static_cast<std::ptrdiff_t>(First), Out.end()); Out.resize(First);
        for (const auto& Clip : Clips) if (Clip.W > 0 && Clip.H > 0) for (auto Element : Elements) { Element.Clip = Clip; Out.push_back(std::move(Element)); }
    }
    if (bDragging && !DragTab.empty()) {
        for (const auto& [Id, B] : Areas) { (void)Id; if (B.Contains(LastPointer)) {
            const auto Edge = DropEdge(LastPointer, B); auto Highlight = B;
            if (Edge == EDockEdge::Bottom) { Highlight.Y += B.H / 2; Highlight.H /= 2; }
            else if (Edge == EDockEdge::Top) Highlight.H /= 2;
            else if (Edge == EDockEdge::Left) Highlight.W /= 2;
            else if (Edge == EDockEdge::Right) { Highlight.X += B.W / 2; Highlight.W /= 2; }
            auto Color = Style.Color("accent"); Color.A = .3f; AddRect(Out, Highlight, Color);
        }}
        AddText(Out, {LastPointer.X + 8, LastPointer.Y, 200, Bar}, Manager->GetDefinitions().at(DragTab).Title);
    }
    if (bWindowMenu || !ContextTab.empty()) {
        AddRect(Out, MenuBounds, Style.Color("widget")); float Y = MenuBounds.Y - MenuOffset;
        const auto Entry = [&](const std::string& Text) { AddText(Out, {MenuBounds.X + 6, Y + 5, MenuBounds.W - 12, Bar}, Text); Out.back().Clip = MenuBounds.Intersect(Geometry.Clip); Y += Bar; };
        if (bWindowMenu) {
            for (const auto& [Id, Definition] : Manager->GetDefinitions()) Entry((Manager->GetLayout().Tabs.at(Id).Placement == ETabPlacement::Closed ? "[ ] " : "[x] ") + Definition.Title);
            Entry("Phone preset"); Entry("Tablet preset"); Entry("Reset this mode");
        } else for (const auto* Text : {"Float window", "Dock in main area", "Collapse left", "Collapse right", "Content drawer", "Close tab"}) Entry(Text);
    }
    float Y = Geometry.Bounds.Y + Geometry.Bounds.H - Bar - 32;
    for (const auto& Toast : Toasts) { FRect B{Geometry.Bounds.X + 40, Y, std::max(0.0f, Geometry.Bounds.W - 80), 26}; AddRect(Out, B, Style.Color("widget")); AddText(Out, B.Inset(FMargin(4)), Toast.Text); Y -= 30; }
    if (ModalContent) {
        AddRect(Out, Geometry.Bounds, {0, 0, 0, .65f}); AddRect(Out, ModalBounds, Style.Color("panel"));
        AddText(Out, ModalBounds.Inset(FMargin(8)), ModalTitle);
        AddText(Out, {ModalBounds.X + 8, ModalBounds.Y + ModalBounds.H - Bar, ModalBounds.W - 16, Bar}, "Cancel                         Accept");
    }
}
FRect SDockingWorkspace::GetTabBounds(const std::string& Id) const { const auto It = TabBounds.find(Id); return It == TabBounds.end() ? FRect{} : It->second; }
FRect SDockingWorkspace::GetContentBounds(const std::string& Id) const { const auto It = ContentBounds.find(Id); return It == ContentBounds.end() ? FRect{} : It->second; }
void SDockingWorkspace::OpenContext(const std::string& Id) { ContextTab = Id; bWindowMenu = false; MenuOffset = 0; Invalidate(); }
void SDockingWorkspace::ActivateMenuRow(std::size_t Row) {
    if (bWindowMenu) {
        if (Row < Manager->GetDefinitions().size()) {
            auto It = Manager->GetDefinitions().begin(); std::advance(It, Row); const auto Id = It->first;
            Manager->OpenTab(Id);
            const auto P = Manager->GetLayout().Tabs.at(Id).Placement;
            if (P == ETabPlacement::LeftSide || P == ETabPlacement::RightSide || P == ETabPlacement::Drawer) TogglePanel(Id);
        } else {
            const auto Mode = Manager->GetLayout().Mode; const auto Choice = Row - Manager->GetDefinitions().size();
            if (Choice <= 2) Manager->ResetLayout(Mode, Choice == 0 ? ELayoutPreset::Phone : Choice == 1 ? ELayoutPreset::Tablet : Manager->GetLayout().Preset);
        }
    } else if (!ContextTab.empty()) {
        const auto Id = ContextTab;
        if (Row == 0) Manager->FloatTab(Id, {80, 48, 280, 180});
        else if (Row == 1) { auto Node = Manager->GetLayout().Root; while (!Node.Children.empty()) Node = Node.Children.front(); Manager->DockTab(Id, Node.Id, EDockEdge::Center); }
        else if (Row == 2) Manager->SetPlacement(Id, ETabPlacement::LeftSide);
        else if (Row == 3) Manager->SetPlacement(Id, ETabPlacement::RightSide);
        else if (Row == 4) Manager->SetPlacement(Id, ETabPlacement::Drawer);
        else if (Row == 5) Manager->CloseTab(Id);
    }
    bWindowMenu = false; ContextTab.clear(); Invalidate();
}
bool SDockingWorkspace::IsChromeExposed(const FChrome& Item, FVector2 Position) const {
    bool bAboveItem = Item.Tab.empty() || Manager->GetLayout().Tabs.at(Item.Tab).Placement != ETabPlacement::Floating;
    for (const auto& Id : Manager->GetLayout().FloatingOrder) {
        if (Id == Item.Tab) { bAboveItem = true; continue; }
        if (bAboveItem && (GetTabBounds(Id).Contains(Position) || GetContentBounds(Id).Contains(Position))) return false;
    }
    if (!OpenPanel.empty() && Item.Tab != OpenPanel && GetContentBounds(OpenPanel).Contains(Position) &&
        (Item.Tab.empty() || Manager->GetLayout().Tabs.at(Item.Tab).Placement != ETabPlacement::Floating)) return false;
    return true;
}
void SDockingWorkspace::TogglePanel(const std::string& Id) {
    CheckThread(); if (!Manager || !Manager->GetLayout().Tabs.contains(Id)) return;
    OpenPanel = OpenPanel == Id ? "" : Id; Invalidate();
}
void SDockingWorkspace::ShowPanel(const std::string& Id) {
    CheckThread(); if (!Manager || !Manager->GetLayout().Tabs.contains(Id)) return;
    const auto P=Manager->GetLayout().Tabs.at(Id).Placement;
    if (P==ETabPlacement::LeftSide || P==ETabPlacement::RightSide || P==ETabPlacement::Drawer) {
        if (OpenPanel!=Id) { OpenPanel=Id; Invalidate(); }
    } else Manager->OpenTab(Id);
}
bool SDockingWorkspace::ShowModal(std::string Title, FWidget Content, std::function<void(bool)> Result) {
    CheckThread(); if (Title.empty() || ModalContent || !Adopt(Content)) return false;
    ModalTitle = std::move(Title); ModalContent = std::move(Content); ModalResult = std::move(Result);
    Children.push_back(ModalContent); bWindowMenu = false; ContextTab.clear(); DragTab.clear(); DragKind = 0; bDragging = false; Invalidate(); return true;
}
void SDockingWorkspace::DismissModal(bool bAccepted) {
    CheckThread(); if (!ModalContent) return;
    Orphan(ModalContent); std::erase(Children, ModalContent); ModalContent.reset(); ModalTitle.clear();
    auto Result = std::move(ModalResult); ModalResult = {}; Invalidate(); if (Result) Result(bAccepted);
}
void SDockingWorkspace::Notify(std::string Text, double Seconds) {
    CheckThread(); if (Text.empty() || !std::isfinite(Seconds) || Seconds <= 0) return;
    if (Toasts.size() == 8) Toasts.erase(Toasts.begin());
    Toasts.push_back({Text.substr(0, 256), std::min(Seconds, 60.0)}); Invalidate();
}
void SDockingWorkspace::TickNotifications(double Delta) {
    if (Toasts.empty()) return;
    for (auto& Toast : Toasts) Toast.Remaining -= Delta;
    if (std::erase_if(Toasts, [](const auto& Toast) { return Toast.Remaining <= 0; })) Invalidate();
}
FReply SDockingWorkspace::HandleEvent(const FUIEvent& E) {
    if (!Manager) return {};
    if (E.Type == EEventType::PointerCancel || (E.Type == EEventType::KeyDown && E.Key == EKey::Escape)) {
        const bool bHadOverlay = bWindowMenu || !ContextTab.empty() || !OpenPanel.empty() || DragKind != 0 || ModalContent;
        if (DragKind == SplitHorizontal + 1 || DragKind == SplitVertical + 1) Manager->SetSplitRatio(DragNode, SplitStartRatio);
        else if (DragKind == ResizeCorner + 1) Manager->SetFloatingBounds(DragTab, DragBounds);
        DragKind = 0; DragTab.clear(); bDragging = false; bWindowMenu = false; ContextTab.clear(); OpenPanel.clear();
        bMenuPointer = false;
        if (ModalContent && E.Type == EEventType::KeyDown) DismissModal(false);
        Invalidate(); return bHadOverlay ? FReply::Handled().ReleasePointer() : FReply{};
    }
    if ((bWindowMenu || !ContextTab.empty()) && E.Type == EEventType::Wheel && MenuBounds.Contains(E.Position)) {
        MenuOffset = std::max(0.0f, MenuOffset - E.WheelDelta * Bar); Invalidate(); return FReply::Handled();
    }
    if (bMenuPointer && E.Type == EEventType::PointerMove) {
        if (std::abs(E.Position.Y - DragStart.Y) > 6) MenuPressedRow = -1;
        MenuOffset = std::max(0.0f, MenuStartOffset + DragStart.Y - E.Position.Y); Invalidate(); return FReply::Handled();
    }
    if (bMenuPointer && E.Type == EEventType::PointerUp) {
        bMenuPointer = false;
        const int Row = static_cast<int>((E.Position.Y - MenuBounds.Y + MenuOffset) / Bar);
        if (MenuPressedRow == Row && MenuBounds.Contains(E.Position)) ActivateMenuRow(static_cast<std::size_t>(Row));
        return FReply::Handled().ReleasePointer();
    }
    if (ModalContent) {
        if (E.Type == EEventType::KeyDown) {
            if (E.Key == EKey::Enter) { DismissModal(true); return FReply::Handled(); }
            return {};
        }
        if (E.Type == EEventType::PointerDown && ModalBounds.Contains(E.Position) && E.Position.Y >= ModalBounds.Y + ModalBounds.H - Bar) {
            DismissModal(E.Position.X > ModalBounds.X + ModalBounds.W / 2); return FReply::Handled().SetFocus();
        }
        if (!ModalContent->GetGeometry().Clip.Contains(E.Position)) return FReply::Handled();
        return {};
    }
    if (E.Type == EEventType::KeyDown && E.Key == EKey::Space && !ContextTab.empty()) { bWindowMenu = false; return FReply::Handled(); }
    if (E.Type == EEventType::PointerDown) {
        if (bWindowMenu || !ContextTab.empty()) {
            if (MenuBounds.Contains(E.Position)) {
                bMenuPointer = true; MenuStartOffset = MenuOffset; DragStart = E.Position;
                MenuPressedRow = static_cast<int>((E.Position.Y - MenuBounds.Y + MenuOffset) / Bar);
                return FReply::Handled().CapturePointer().SetFocus();
            }
            bWindowMenu = false; ContextTab.clear(); Invalidate(); return FReply::Handled().SetFocus();
        }
        if (!OpenPanel.empty() && !GetContentBounds(OpenPanel).Contains(E.Position)) {
            const bool bPanelButton = std::any_of(Chrome.begin(), Chrome.end(), [&](const auto& Item) {
                return (Item.Kind == SideButton || Item.Kind == DrawerButton) && Item.Bounds.Contains(E.Position);
            });
            if (!bPanelButton) { OpenPanel.clear(); Invalidate(); return FReply::Handled(); }
        }
        if (WindowButton.Contains(E.Position)) { bWindowMenu = true; MenuOffset = 0; Invalidate(); return FReply::Handled().SetFocus(); }
        for (auto It = Chrome.rbegin(); It != Chrome.rend(); ++It) if (It->Bounds.Contains(E.Position) && IsChromeExposed(*It, E.Position)) {
            const auto Item = *It;
            if (Item.Kind == SideButton || Item.Kind == DrawerButton) TogglePanel(Item.Tab);
            else if (Item.Kind == ContextButton || E.bSecondary) OpenContext(Item.Tab);
            else if (Item.Kind == CloseButton) Manager->CloseTab(Item.Tab);
            else {
                DragKind = Item.Kind + 1; DragTab = Item.Tab; DragNode = Item.Node; DragStart = LastPointer = E.Position; bDragging = false;
                if (!DragTab.empty()) { Manager->ActivateTab(DragTab); DragBounds = Manager->GetLayout().Tabs.at(DragTab).Bounds; }
                for (const auto& [Id, Bounds] : Areas) if (Id == DragNode) SplitBounds = Bounds;
                const auto FindRatio = [&](const auto& Self, const FDockNode& Node) -> float {
                    if (Node.Id == DragNode) return Node.Ratio;
                    for (const auto& Child : Node.Children) { const float Result = Self(Self, Child); if (Result >= 0) return Result; } return -1;
                };
                SplitStartRatio = FindRatio(FindRatio, Manager->GetLayout().Root);
                return FReply::Handled().CapturePointer().SetFocus();
            }
            return FReply::Handled().SetFocus();
        }
        // Reserve edge gestures before children see them.
        if (E.Position.X < Geometry.Bounds.X + Rail || E.Position.X > Geometry.Bounds.X + Geometry.Bounds.W - Rail) {
            DragKind = E.Position.X < Geometry.Bounds.X + Rail ? 20 : 21; DragStart = E.Position; return FReply::Handled().CapturePointer();
        }
        for (auto It = Manager->GetLayout().FloatingOrder.rbegin(); It != Manager->GetLayout().FloatingOrder.rend(); ++It) if (GetContentBounds(*It).Contains(E.Position)) { Manager->ActivateTab(*It); break; }
    }
    if (DragKind && E.Type == EEventType::PointerMove) {
        LastPointer = E.Position; const float DX = E.Position.X - DragStart.X, DY = E.Position.Y - DragStart.Y;
        bDragging = bDragging || DX * DX + DY * DY >= 64;
        if (!bDragging) return FReply::Handled();
        if (DragKind == SplitHorizontal + 1 || DragKind == SplitVertical + 1) {
            const bool bVertical = DragKind == SplitVertical + 1;
            const float Length = std::max(1.0f, (bVertical ? SplitBounds.H : SplitBounds.W) - Handle);
            Manager->SetSplitRatio(DragNode, SplitStartRatio + (bVertical ? DY : DX) / Length);
        } else if (DragKind == ResizeCorner + 1) Manager->SetFloatingBounds(DragTab, {DragBounds.X, DragBounds.Y, std::max(120.0f, DragBounds.W + DX), std::max(80.0f, DragBounds.H + DY)});
        Invalidate(); return FReply::Handled();
    }
    if (DragKind && E.Type == EEventType::PointerUp) {
        const float DX = E.Position.X - DragStart.X;
        if (DragKind >= 20 && std::abs(DX) > 32) {
            const auto Side = DragKind == 20 ? ETabPlacement::LeftSide : ETabPlacement::RightSide;
            if ((DragKind == 20 && DX > 0) || (DragKind == 21 && DX < 0)) for (const auto& [Id, Tab] : Manager->GetLayout().Tabs) if (Tab.Placement == Side) { TogglePanel(Id); break; }
        } else if (bDragging && (DragKind == TabHeader + 1 || DragKind == FloatHeader + 1)) {
            bool bDocked = false;
            // Floating headers cover underlying dock targets; dropping there moves the window.
            bool bOverFloat = false;
            for (const auto& Id : Manager->GetLayout().FloatingOrder) if (Id != DragTab && (GetContentBounds(Id).Contains(E.Position) || GetTabBounds(Id).Contains(E.Position))) bOverFloat = true;
            if (!bOverFloat) for (auto It = Areas.rbegin(); It != Areas.rend(); ++It) if (It->second.Contains(E.Position)) {
                if (DragKind == FloatHeader + 1 && DropEdge(E.Position, It->second) == EDockEdge::Center) continue;
                bDocked = Manager->DockTab(DragTab, It->first, DropEdge(E.Position, It->second)); if (bDocked) break;
            }
            if (!bDocked) {
                auto Bounds = DragBounds;
                if (DragKind == TabHeader + 1) { Bounds.X = E.Position.X - Geometry.Bounds.X - 40; Bounds.Y = E.Position.Y - Geometry.Bounds.Y; }
                else { Bounds.X += E.Position.X - DragStart.X; Bounds.Y += E.Position.Y - DragStart.Y; }
                Bounds = Fit(Bounds, {0, Bar, Geometry.Bounds.W, std::max(0.0f, Geometry.Bounds.H - Bar)});
                Bounds.W = std::max(120.0f, Bounds.W); Bounds.H = std::max(80.0f, Bounds.H); Manager->FloatTab(DragTab, Bounds);
            }
        }
        DragKind = 0; DragTab.clear(); bDragging = false; Invalidate(); return FReply::Handled().ReleasePointer();
    }
    return {};
}
} // namespace LSG::Slate
