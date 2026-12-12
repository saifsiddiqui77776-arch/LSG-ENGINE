#include "UIDesigner.h"

#include <set>

namespace LSG::UIDesigner {
using namespace Slate;
using namespace GameUI;
namespace {
std::shared_ptr<STextBlock> Label(std::string Text) {
    auto W = std::make_shared<STextBlock>();
    W->SetText(std::move(Text));
    return W;
}
std::shared_ptr<SButton> Button(std::string Text, std::function<void()> Fn) {
    auto W = std::make_shared<SButton>();
    W->SetText(std::move(Text));
    W->SetOnClicked(std::move(Fn));
    return W;
}
void Add(const std::shared_ptr<SVerticalBox>& Box, FWidget Widget) {
    Box->AddSlot(FSlot{.Widget = std::move(Widget), .Padding = FMargin(3)});
}
FWidget Scroll(const std::shared_ptr<SVerticalBox>& Box) {
    auto S = std::make_shared<SScrollBox>();
    S->SetContent(Box);
    return S;
}
void TextField(const std::shared_ptr<SVerticalBox>& Box, const std::string& Name,
               const std::string& Value, std::function<void(std::string)> Fn) {
    Add(Box, Label(Name));
    auto E = std::make_shared<SEditableTextBox>();
    E->SetText(Value);
    E->OnCommitted = [Fn = std::move(Fn)](const std::string& V) { Fn(V); };
    Add(Box, E);
}
void NumberField(const std::shared_ptr<SVerticalBox>& Box, const std::string& Name, float Value,
                 float Min, float Max, std::function<void(float)> Fn, float Step = 1) {
    Add(Box, Label(Name));
    auto E = std::make_shared<SSpinBox>();
    E->SetRange(Min, Max, Step);
    E->SetValue(Value);
    E->OnValueChanged = std::move(Fn);
    Add(Box, E);
}
}  // namespace
const std::vector<FPlannedTool>& PlannedTools() {
    static const std::vector<FPlannedTool> Tools = {{"Docking / floating tabs", "10"},
                                                    {"Global editor / undo history", "11"},
                                                    {"Asset registry / browser", "13 / 14"},
                                                    {"Graph / Blueprint bindings", "21 / 22"},
                                                    {"Play in Editor", "23"},
                                                    {"Package game", "36"},
                                                    {"Editor languages / accessibility", "38"}};
    return Tools;
}
class SDesignerWorkspace : public SPanel {
   public:
    int Pane = 0;  // On narrow screens: canvas, widgets, properties.
   protected:
    FVector2 ComputeDesiredSize() override { return {640, 240}; }
    void OnArrange() override {
        if (Slots.size() != 3) return;
        const auto B = Geometry.Bounds;
        if (B.W < 620) {
            for (std::size_t I = 0; I < Slots.size(); ++I) {
                const bool bShow = static_cast<int>(I) == (Pane == 1 ? 0 : Pane == 2 ? 2 : 1);
                Slots[I].Widget->SetVisibility(bShow ? EVisibility::Visible
                                                     : EVisibility::Collapsed);
                ArrangeSlot(Slots[I], bShow ? B : FRect{});
            }
        } else {
            const float Side = std::clamp(B.W * .23f, 156.0f, 260.0f);
            for (auto& S : Slots) S.Widget->SetVisibility(EVisibility::Visible);
            ArrangeSlot(Slots[0], {B.X, B.Y, Side, B.H});
            ArrangeSlot(Slots[1], {B.X + Side + 4, B.Y, B.W - Side * 2 - 8, B.H});
            ArrangeSlot(Slots[2], {B.X + B.W - Side, B.Y, Side, B.H});
        }
    }
};
class SDesignerSurface : public SWidget {
   public:
    FGameUI* Player = nullptr;  // Non-owning, game-thread lifetime is bounded by FUIDesigner.
    const FWidgetBlueprint* Document = nullptr;
    std::uint32_t Selected = 0;
    bool bInteractive = false, bGraph = false;
    FDrawList Draw;
    std::function<void(std::uint32_t)> OnSelect;
    std::function<void(FWidgetNode, bool)> OnMove;
    FRect PreviewBounds;
    bool IsFocusable() const override { return true; }
    bool SupportsTextInput() const override {
        const auto F = Player->GetApplication().GetFocus();
        return bInteractive && F && F->SupportsTextInput();
    }
    std::string GetEditableText() const override {
        const auto F = Player->GetApplication().GetFocus();
        return F ? F->GetEditableText() : std::string{};
    }
    FReply OnEvent(const FUIEvent& Event) override { return Handle(Event); }

   protected:
    FVector2 ComputeDesiredSize() override { return {400, 240}; }
    void OnArrange() override {
        const auto S = Player->GetLogicalSize();
        const auto B = Geometry.Bounds.Inset(FMargin(8));
        Zoom = std::max(.0001f, std::min(B.W / std::max(1.0f, S.X), B.H / std::max(1.0f, S.Y)));
        PreviewBounds = {B.X + (B.W - S.X * Zoom) / 2, B.Y + (B.H - S.Y * Zoom) / 2, S.X * Zoom,
                         S.Y * Zoom};
    }
    void OnPaint(FDrawList& Out) const override {
        AddRect(Out, Geometry.Bounds, FSlateStyleSet::Get().Color("window"));
        if (bGraph) {
            AddText(Out, Geometry.Bounds.Inset(FMargin(12)), "Graph: Coming Soon - Phase 21 / 22");
            return;
        }
        AddRect(Out, PreviewBounds, {.08f, .09f, .12f, 1});
        if (!bInteractive) {
            for (float X = PreviewBounds.X; X < PreviewBounds.X + PreviewBounds.W;
                 X += std::max(8.0f, 64 * Zoom))
                AddRect(Out, {X, PreviewBounds.Y, 1, PreviewBounds.H}, {.12f, .13f, .16f, 1});
            for (float Y = PreviewBounds.Y; Y < PreviewBounds.Y + PreviewBounds.H;
                 Y += std::max(8.0f, 64 * Zoom))
                AddRect(Out, {PreviewBounds.X, Y, PreviewBounds.W, 1}, {.12f, .13f, .16f, 1});
        }
        for (auto E : Draw) {
            E.Bounds = Transform(E.Bounds);
            E.Clip = Transform(E.Clip).Intersect(PreviewBounds).Intersect(Geometry.Clip);
            E.RoundedClip = Transform(E.RoundedClip);
            E.Control1 = Point(E.Control1);
            E.Control2 = Point(E.Control2);
            E.End = Point(E.End);
            E.FontSize *= Zoom;
            E.Radius *= Zoom;
            E.BorderWidth *= Zoom;
            E.ClipRadius *= Zoom;
            E.Slice = FMargin(E.Slice.Left * Zoom, E.Slice.Top * Zoom, E.Slice.Right * Zoom,
                              E.Slice.Bottom * Zoom);
            Out.push_back(std::move(E));
        }
        if (!bInteractive)
            if (auto W = Player->GetWidget(Selected)) {
                const auto B = Transform(W->GetGeometry().Bounds);
                FDrawElement Border;
                Border.Bounds = B;
                Border.Clip = Geometry.Clip.Intersect(PreviewBounds);
                Border.Color = FSlateStyleSet::Get().Color("accent");
                Border.BorderWidth = 1;
                Out.push_back(Border);
                AddRect(Out, {B.X + B.W - 8, B.Y + B.H - 8, 8, 8}, Border.Color);
                if (const auto* N = Document->Find(Selected); N && N->Parent) {
                    if (auto P = Player->GetWidget(N->Parent)) {
                        const auto Parent = P->GetGeometry().Bounds;
                        for (auto Anchor : {N->Layout.AnchorMin, N->Layout.AnchorMax}) {
                            const auto A = Point(
                                {Parent.X + Parent.W * Anchor.X, Parent.Y + Parent.H * Anchor.Y});
                            AddRect(Out, {A.X - 3, A.Y - 3, 6, 6}, {1, .65f, .15f, 1});
                        }
                    }
                }
            }
    }

   private:
    float Zoom = 1;
    bool bDragging = false, bResize = false, bMoved = false;
    FVector2 Start;
    FWidgetNode Original;
    FVector2 Point(FVector2 P) const {
        return {PreviewBounds.X + P.X * Zoom, PreviewBounds.Y + P.Y * Zoom};
    }
    FRect Transform(FRect B) const {
        const auto P = Point({B.X, B.Y});
        return {P.X, P.Y, B.W * Zoom, B.H * Zoom};
    }
    FReply Handle(FUIEvent E) {
        if (bGraph) return {};
        if (bInteractive) {
            E.Position = {(E.Position.X - PreviewBounds.X) / Zoom * Player->GetDPIScale(),
                          (E.Position.Y - PreviewBounds.Y) / Zoom * Player->GetDPIScale()};
            const auto Type = E.Type;
            Player->RouteEvent(std::move(E));
            auto Reply = FReply::Handled();
            if (Type == EEventType::PointerDown) Reply.CapturePointer().SetFocus();
            if (Type == EEventType::PointerUp || Type == EEventType::PointerCancel)
                Reply.ReleasePointer();
            return Reply;
        }
        if (E.Type == EEventType::PointerDown && PreviewBounds.Contains(E.Position)) {
            const auto Id = Player->Pick(
                {(E.Position.X - PreviewBounds.X) / Zoom, (E.Position.Y - PreviewBounds.Y) / Zoom});
            if (!Id) return FReply::Handled();
            if (Id) {
                Selected = Id;
                OnSelect(Id);
            }
            const auto* N = Document->Find(Selected);
            if (!N || !N->Parent) return FReply::Handled().SetFocus();
            const auto* P = Document->Find(N->Parent);
            if (!P || P->Kind != EWidgetKind::Canvas) return FReply::Handled().SetFocus();
            Original = *N;
            Start = E.Position;
            bDragging = true;
            bMoved = false;
            const auto B = Transform(Player->GetWidget(Id)->GetGeometry().Bounds);
            bResize = E.Position.X > B.X + B.W - 16 && E.Position.Y > B.Y + B.H - 16;
            return FReply::Handled().CapturePointer().SetFocus();
        }
        if (bDragging && E.Type == EEventType::PointerMove) {
            auto N = Original;
            auto& O = N.Layout.Offsets;
            const float DX = (E.Position.X - Start.X) / Zoom, DY = (E.Position.Y - Start.Y) / Zoom;
            if (std::abs(DX) + std::abs(DY) < 1 && !bMoved) return FReply::Handled();
            if (bResize) {
                O.W = std::max(16.0f,
                               O.W + (N.Layout.AnchorMin.X == N.Layout.AnchorMax.X ? DX : -DX));
                O.H = std::max(16.0f,
                               O.H + (N.Layout.AnchorMin.Y == N.Layout.AnchorMax.Y ? DY : -DY));
            } else {
                O.X += DX;
                O.Y += DY;
            }
            OnMove(std::move(N), !bMoved);
            bMoved = true;
            return FReply::Handled();
        }
        if (E.Type == EEventType::PointerUp || E.Type == EEventType::PointerCancel) {
            bDragging = false;
            return FReply::Handled().ReleasePointer();
        }
        return {};
    }
};
FUIDesigner::FUIDesigner() : Document(FWidgetBlueprint::MainMenu()) {
    Preview.GetData()->Fields = {
        {"Health", .75f}, {"Score", std::string("Score: 0")}, {"Status", std::string("Ready")}};
    Preview.GetData()->OnAction = [this](const std::string& Action) { OnAction(Action); };
    Main = std::make_shared<SVerticalBox>();
    auto Header = std::make_shared<SOverlay>();
    Header->AddSlot(FSlot{.Widget = Label("LSG ENGINE  /  UI Designer"), .Padding = FMargin(6)});
    Add(Main, Header);
    auto Toolbar = std::make_shared<SWrapBox>();
    Toolbar->SetWrapWidth(4096);
    const auto Tool = [&](std::string Name, std::function<void()> Fn) {
        Toolbar->AddSlot(
            FSlot{.Widget = Button(std::move(Name), std::move(Fn)), .Padding = FMargin(2)});
    };
    Tool("Save", [this] { Save(); });
    Tool("Open", [this] { Open(); });
    Tool("Undo", [this] { Undo(); });
    Tool("Redo", [this] { Redo(); });
    Tool("Designer", [this] {
        bGraph = false;
        SetInteractive(false);
        Workspace->Pane = 0;
    });
    Tool("Preview", [this] {
        bGraph = false;
        SetInteractive(!bInteractive);
        Workspace->Pane = 0;
    });
    Tool("Graph", [this] {
        SetInteractive(false);
        bGraph = true;
        Workspace->Pane = 0;
        Status = "Graph scripting: Coming Soon - Phase 21 / 22";
    });
    Tool("Widgets", [this] { Workspace->Pane = 1; });
    Tool("Properties", [this] { Workspace->Pane = 2; });
    auto Templates = std::make_shared<SComboBox>();
    Templates->SetOptions({"Main Menu", "Game HUD"});
    Templates->OnSelectionChanged = [this](std::size_t I) {
        SetDocument(I == 0 ? FWidgetBlueprint::MainMenu() : FWidgetBlueprint::HUD());
    };
    Toolbar->AddSlot(FSlot{.Widget = Templates, .Padding = FMargin(2)});
    auto Device = std::make_shared<SComboBox>();
    Device->SetOptions({"1280 x 720", "1920 x 1080", "2400 x 1080", "720 x 1280", "2048 x 1536"});
    Device->OnSelectionChanged = [this](std::size_t I) {
        const FVector2 Sizes[] = {
            {1280, 720}, {1920, 1080}, {2400, 1080}, {720, 1280}, {2048, 1536}};
        SetResolution(Sizes[std::min<std::size_t>(I, 4)]);
    };
    Toolbar->AddSlot(FSlot{.Widget = Device, .Padding = FMargin(2)});
    auto More = std::make_shared<SVerticalBox>();
    for (const auto& T : PlannedTools()) {
        auto B = Button(std::string(T.Name) + " - Coming Soon - Phase " + T.Phases, {});
        B->SetEnabled(false);
        Add(More, B);
    }
    auto Tools = std::make_shared<SComboButton>();
    Tools->Initialize("Coming Soon", Scroll(More));
    Toolbar->AddSlot(FSlot{.Widget = Tools, .Padding = FMargin(2)});
    Add(Main, Toolbar);
    Workspace = std::make_shared<SDesignerWorkspace>();
    Left = std::make_shared<SBox>();
    Right = std::make_shared<SBox>();
    Surface = std::make_shared<SDesignerSurface>();
    Surface->Player = &Preview;
    Surface->Document = &Document;
    Surface->OnSelect = [this](std::uint32_t Id) { Select(Id); };
    Surface->OnMove = [this](FWidgetNode N, bool bFirst) { UpdateWidget(std::move(N), bFirst); };
    Workspace->AddSlot(FSlot{.Widget = Left});
    Workspace->AddSlot(FSlot{.Widget = Surface});
    Workspace->AddSlot(FSlot{.Widget = Right});
    Main->AddSlot(FSlot{.Widget = Workspace, .Fill = 1});
    StatusLabel = Label(Status);
    Add(Main, StatusLabel);
    Application.SetRoot(Main);
}
FUIDesigner::~FUIDesigner() {
    Application.CancelInput();
    Preview.GetData()->OnAction = {};
    Surface->OnSelect = {};
    Surface->OnMove = {};
}
void FUIDesigner::PushHistory() {
    UndoStack.push_back(Document.ToJson());
    if (UndoStack.size() > 16) UndoStack.erase(UndoStack.begin());
    RedoStack.clear();
}
void FUIDesigner::Changed() {
    bPanelsDirty = true;
    bRuntimeDirty = true;
    bDirty = Document.ToJson() != SavedJson;
}
bool FUIDesigner::Commit(FWidgetBlueprint Value, bool bHistory) {
    std::string Error;
    if (!Value.Validate(Error)) {
        Status = Error;
        return false;
    }
    if (Value.ToJson() == Document.ToJson()) return true;
    if (bHistory) PushHistory();
    Document = std::move(Value);
    Changed();
    return true;
}
bool FUIDesigner::SetDocument(const FWidgetBlueprint& Value) {
    if (!Commit(Value, true)) return false;
    for (const auto& N : Document.Nodes)
        if (!N.Parent) Selected = N.Id;
    bPanelsDirty = true;
    SetInteractive(false);
    Status = "Opened " + Document.Name;
    return true;
}
void FUIDesigner::Select(std::uint32_t Id) {
    if (Document.Find(Id)) {
        Selected = Id;
        bPanelsDirty = true;
    }
}
bool FUIDesigner::AddWidget(EWidgetKind Kind) {
    if (Document.Nodes.size() >= FWidgetBlueprint::MaxNodes || static_cast<unsigned>(Kind) >= 14)
        return false;
    auto New = Document;
    const auto* Parent = New.Find(Selected);
    while (Parent && !IsPanel(Parent->Kind) && Parent->Kind != EWidgetKind::Button)
        Parent = New.Find(Parent->Parent);
    if (!Parent) return false;
    FWidgetNode N;
    N.Parent = Parent->Id;
    N.Kind = Kind;
    for (const auto& W : New.Nodes) N.Id = std::max(N.Id, W.Id);
    ++N.Id;
    N.Name = std::string(WidgetKindName(Kind)) + "_" + std::to_string(N.Id);
    N.Text = WidgetKindName(Kind);
    std::set<std::string> Names;
    for (const auto& W : New.Nodes) Names.insert(W.Name);
    while (Names.contains(N.Name)) N.Name += "_";
    if (IsPanel(Kind)) N.Layout.Offsets = {80, 120, 560, 320};
    if (Kind == EWidgetKind::ListView) {
        N.Items = {"First item", "Second item", "Third item"};
        N.Layout.Offsets.H = 240;
    }
    New.Nodes.push_back(N);
    if (!Commit(std::move(New), true)) return false;
    Selected = N.Id;
    Workspace->Pane = 0;
    Status = "Added " + N.Name;
    return true;
}
bool FUIDesigner::UpdateWidget(FWidgetNode Node, bool bRecordHistory) {
    auto New = Document;
    auto* N = New.Find(Node.Id);
    if (!N) return false;
    *N = std::move(Node);
    return Commit(std::move(New), bRecordHistory);
}
bool FUIDesigner::DeleteSelected() {
    const auto* N = Document.Find(Selected);
    if (!N || !N->Parent) {
        Status = "The root cannot be deleted";
        return false;
    }
    const auto Parent = N->Parent;
    std::set<std::uint32_t> Removed{Selected};
    for (std::size_t I = 0; I < Document.Nodes.size(); ++I)
        for (const auto& W : Document.Nodes)
            if (Removed.contains(W.Parent)) Removed.insert(W.Id);
    auto New = Document;
    std::erase_if(New.Nodes, [&](const auto& W) { return Removed.contains(W.Id); });
    std::erase_if(New.Animations, [&](const auto& A) { return Removed.contains(A.Target); });
    if (!Commit(std::move(New), true)) return false;
    Selected = Parent;
    return true;
}
bool FUIDesigner::ReparentSelected(std::uint32_t Parent) {
    const auto* N = Document.Find(Selected);
    if (!N || !N->Parent) return false;
    auto Value = *N;
    Value.Parent = Parent;
    return UpdateWidget(std::move(Value));
}
bool FUIDesigner::DuplicateSelected() {
    const auto* N = Document.Find(Selected);
    if (!N || !N->Parent) return false;
    auto New = Document;
    std::set<std::uint32_t> Subtree{Selected};
    for (std::size_t I = 0; I < Document.Nodes.size(); ++I)
        for (const auto& W : Document.Nodes)
            if (Subtree.contains(W.Parent)) Subtree.insert(W.Id);
    std::uint32_t Max = 0;
    std::map<std::uint32_t, std::uint32_t> Ids;
    std::set<std::string> Names;
    for (const auto& W : Document.Nodes) {
        Max = std::max(Max, W.Id);
        Names.insert(W.Name);
    }
    for (auto Id : Subtree) Ids[Id] = ++Max;
    for (auto W : Document.Nodes)
        if (Subtree.contains(W.Id)) {
            const auto OldId = W.Id;
            W.Id = Ids[W.Id];
            if (Ids.contains(W.Parent)) W.Parent = Ids[W.Parent];
            while (Names.contains(W.Name)) W.Name += "_Copy";
            Names.insert(W.Name);
            if (OldId == Selected) {
                W.Layout.Offsets.X += 24;
                W.Layout.Offsets.Y += 24;
            }
            New.Nodes.push_back(std::move(W));
        }
    if (!Commit(std::move(New), true)) return false;
    Selected = Ids[Selected];
    return true;
}
bool FUIDesigner::Undo() {
    if (UndoStack.empty()) return false;
    FWidgetBlueprint New;
    std::string Error;
    if (!FWidgetBlueprint::FromJson(UndoStack.back(), New, Error)) return false;
    RedoStack.push_back(Document.ToJson());
    UndoStack.pop_back();
    Document = std::move(New);
    if (!Document.Find(Selected)) Selected = Document.Nodes.front().Id;
    Changed();
    return true;
}
bool FUIDesigner::Redo() {
    if (RedoStack.empty()) return false;
    FWidgetBlueprint New;
    std::string Error;
    if (!FWidgetBlueprint::FromJson(RedoStack.back(), New, Error)) return false;
    UndoStack.push_back(Document.ToJson());
    RedoStack.pop_back();
    Document = std::move(New);
    if (!Document.Find(Selected)) Selected = Document.Nodes.front().Id;
    Changed();
    return true;
}
bool FUIDesigner::Save() {
    if (StoragePath.empty()) {
        Status = "No document storage path configured";
        return false;
    }
    std::string Error;
    if (!Document.Save(StoragePath, Error)) {
        Status = Error;
        return false;
    }
    SavedJson = Document.ToJson();
    bDirty = false;
    Status = "Saved " + Document.Name;
    return true;
}
bool FUIDesigner::Open() {
    FWidgetBlueprint New;
    std::string Error;
    if (!FWidgetBlueprint::Load(StoragePath, New, Error)) {
        Status = Error;
        return false;
    }
    if (!SetDocument(New)) return false;
    SavedJson = Document.ToJson();
    bDirty = false;
    return true;
}
bool FUIDesigner::IsDirty() const { return bDirty; }
void FUIDesigner::SetInteractive(bool bValue) {
    Application.CancelInput();
    Preview.GetApplication().CancelInput();
    bInteractive = bValue;
    Status = bValue ? "Interactive preview - game actions run locally"
                    : "Designer - tap to select, drag to move or resize";
}
void FUIDesigner::SetResolution(FVector2 Value) {
    if (std::isfinite(Value.X) && std::isfinite(Value.Y) && Value.X >= 320 && Value.Y >= 320 &&
        Value.X <= 8192 && Value.Y <= 8192)
        Resolution = Value;
}
FRect FUIDesigner::GetSurfaceBounds() const { return Surface->GetGeometry().Bounds; }
FRect FUIDesigner::GetPreviewBounds() const { return Surface->PreviewBounds; }
FRect FUIDesigner::GetToolBounds(const std::string& Name) const {
    std::function<FRect(FWidget)> Find = [&](FWidget W) -> FRect {
        if (W->GetTypeName() == "SButton") {
            const auto Child = std::static_pointer_cast<SButton>(W)->GetContent();
            if (Child && Child->GetTypeName() == "STextBlock" &&
                std::static_pointer_cast<STextBlock>(Child)->GetText() == Name)
                return W->GetGeometry().Bounds;
        }
        for (auto C : W->GetChildren()) {
            const auto B = Find(C);
            if (B.W > 0 && B.H > 0) return B;
        }
        return {};
    };
    return Find(Main);
}
void FUIDesigner::OnAction(const std::string& Action) {
    ++ActionCount;
    auto D = Preview.GetData();
    if (Action == "Damage") {
        auto& Health = D->Fields["Health"];
        const auto* V = std::get_if<float>(&Health);
        Health = std::max(0.0f, (V ? *V : 1.0f) - .1f);
        D->Fields["Score"] = std::string("Score: ") + std::to_string(ActionCount * 10);
    }
    D->Fields["Status"] = Action + " pressed";
    Status = "Preview action: " + Action;
}
void FUIDesigner::BuildPanels() {
    auto Widgets = std::make_shared<SVerticalBox>();
    Add(Widgets, Label("PALETTE - tap to add"));
    auto Palette = std::make_shared<SListView>();
    std::vector<FListItem> Items;
    for (unsigned I = 0; I < 14; ++I)
        Items.push_back({I + 1, WidgetKindName(static_cast<EWidgetKind>(I)), 0, false, false});
    Palette->SetItems(std::move(Items));
    Palette->SetRowHeight(40);
    Palette->OnSelectionChanged = [this](std::uint64_t Id) {
        if (Id >= 1 && Id <= 14) AddWidget(static_cast<EWidgetKind>(Id - 1));
    };
    auto Search = std::make_shared<SSearchBox>();
    std::weak_ptr<SListView> WeakPalette = Palette;
    Search->OnChanged = [WeakPalette](const std::string& Query) {
        if (auto List = WeakPalette.lock()) {
            auto Lower = [](std::string S) {
                for (auto& C : S)
                    if (C >= 'A' && C <= 'Z') C = static_cast<char>(C + ('a' - 'A'));
                return S;
            };
            std::vector<FListItem> Filtered;
            for (unsigned I = 0; I < 14; ++I) {
                const std::string Name = WidgetKindName(static_cast<EWidgetKind>(I));
                if (Lower(Name).find(Lower(Query)) != std::string::npos)
                    Filtered.push_back({I + 1, Name, 0, false, false});
            }
            List->SetItems(std::move(Filtered));
        }
    };
    Add(Widgets, Search);
    auto PaletteBox = std::make_shared<SBox>();
    PaletteBox->SetSize({-1, 160});
    PaletteBox->SetContent(Palette);
    Add(Widgets, PaletteBox);
    Add(Widgets, Label("HIERARCHY"));
    auto Tree = std::make_shared<STreeView>();
    std::vector<FTreeItem> Nodes;
    std::vector<std::uint64_t> Roots;
    for (const auto& N : Document.Nodes) {
        FTreeItem Row{N.Id, (N.Id == Selected ? "> " : "") + N.Name, {}};
        for (const auto& C : Document.Nodes)
            if (C.Parent == N.Id) Row.Children.push_back(C.Id);
        if (!N.Parent) Roots.push_back(N.Id);
        Nodes.push_back(std::move(Row));
    }
    check(Tree->SetTree(std::move(Nodes), Roots));
    for (const auto& N : Document.Nodes) Tree->SetExpanded(N.Id, true);
    Tree->SetRowHeight(40);
    Tree->OnSelectionChanged = [this](std::uint64_t Id) { Select(static_cast<std::uint32_t>(Id)); };
    auto TreeBox = std::make_shared<SBox>();
    TreeBox->SetSize({-1, 240});
    TreeBox->SetContent(Tree);
    Add(Widgets, TreeBox);
    Add(Widgets, Button("Duplicate selected", [this] { DuplicateSelected(); }));
    Add(Widgets, Button("Delete selected", [this] { DeleteSelected(); }));
    if (auto Existing = Left->GetContent())
        std::static_pointer_cast<SScrollBox>(Existing)->SetContent(Widgets);
    else
        Left->SetContent(Scroll(Widgets));
    auto Details = std::make_shared<SVerticalBox>();
    Add(Details, Label("WIDGET PROPERTIES"));
    const auto* Node = Document.Find(Selected);
    if (Node) {
        const auto Id = Node->Id;
        const auto Edit = [this, Id](auto Fn) {
            if (const auto* Current = Document.Find(Id)) {
                auto N = *Current;
                Fn(N);
                UpdateWidget(std::move(N));
            }
        };
        TextField(Details, "Name (Enter to apply)", Node->Name,
                  [Edit](std::string V) { Edit([&](auto& N) { N.Name = std::move(V); }); });
        TextField(Details, "Text", Node->Text,
                  [Edit](std::string V) { Edit([&](auto& N) { N.Text = std::move(V); }); });
        if (Node->Parent) {
            auto Parent = std::make_shared<SComboBox>();
            std::vector<std::string> Names;
            std::vector<std::uint32_t> Ids;
            std::size_t Current = 0;
            for (const auto& N : Document.Nodes)
                if ((IsPanel(N.Kind) || N.Kind == EWidgetKind::Button) && N.Id != Id) {
                    if (N.Id == Node->Parent) Current = Ids.size();
                    Names.push_back(N.Name);
                    Ids.push_back(N.Id);
                }
            Add(Details, Label("Parent"));
            Parent->SetOptions(Names);
            Parent->SetSelectedIndex(Current);
            Parent->OnSelectionChanged = [this, Ids](std::size_t I) {
                if (I < Ids.size()) ReparentSelected(Ids[I]);
            };
            Add(Details, Parent);
        }
        auto Anchors = std::make_shared<SComboBox>();
        Anchors->SetOptions(
            {"Top Left", "Center", "Top Right", "Bottom Left", "Bottom Right", "Stretch"});
        Anchors->OnSelectionChanged = [Edit](std::size_t I) {
            Edit([&](auto& N) {
                const FVector2 Points[] = {{0, 0}, {.5f, .5f}, {1, 0}, {0, 1}, {1, 1}, {0, 0}};
                N.Layout.AnchorMin = Points[std::min<std::size_t>(I, 5)];
                N.Layout.AnchorMax = I == 5 ? FVector2{1, 1} : N.Layout.AnchorMin;
                N.Layout.Alignment = I == 5 ? FVector2{} : N.Layout.AnchorMin;
            });
        };
        Add(Details, Label("Anchor preset"));
        Add(Details, Anchors);
        const auto AnchorField = [&](const char* Name, float V, int Index) {
            NumberField(
                Details, Name, V, 0, 1,
                [Edit, Index](float Value) {
                    Edit([&](auto& N) {
                        auto& L = N.Layout;
                        if (Index == 0) L.AnchorMin.X = Value;
                        if (Index == 1) L.AnchorMin.Y = Value;
                        if (Index == 2) L.AnchorMax.X = Value;
                        if (Index == 3) L.AnchorMax.Y = Value;
                        if (Index == 4) L.Alignment.X = Value;
                        if (Index == 5) L.Alignment.Y = Value;
                    });
                },
                .05f);
        };
        AnchorField("Anchor minimum X", Node->Layout.AnchorMin.X, 0);
        AnchorField("Anchor minimum Y", Node->Layout.AnchorMin.Y, 1);
        AnchorField("Anchor maximum X", Node->Layout.AnchorMax.X, 2);
        AnchorField("Anchor maximum Y", Node->Layout.AnchorMax.Y, 3);
        AnchorField("Alignment X", Node->Layout.Alignment.X, 4);
        AnchorField("Alignment Y", Node->Layout.Alignment.Y, 5);
        const auto Offset = [&](const char* Name, float V, int Index, float Min) {
            NumberField(Details, Name, V, Min, 16384, [Edit, Index](float Value) {
                Edit([&](auto& N) {
                    auto& O = N.Layout.Offsets;
                    if (Index == 0) O.X = Value;
                    if (Index == 1) O.Y = Value;
                    if (Index == 2) O.W = Value;
                    if (Index == 3) O.H = Value;
                });
            });
        };
        Offset("Position X / left margin", Node->Layout.Offsets.X, 0, -16384);
        Offset("Position Y / top margin", Node->Layout.Offsets.Y, 1, -16384);
        Offset("Width / right margin", Node->Layout.Offsets.W, 2, 0);
        Offset("Height / bottom margin", Node->Layout.Offsets.H, 3, 0);
        NumberField(Details, "Font size", Node->FontSize, 8, 128,
                    [Edit](float V) { Edit([&](auto& N) { N.FontSize = V; }); });
        NumberField(
            Details, "Value 0..1", Node->Value, 0, 1,
            [Edit](float V) { Edit([&](auto& N) { N.Value = V; }); }, .05f);
        NumberField(
            Details, "Grid row", static_cast<float>(Node->Layout.Row), 0, 63,
            [Edit](float V) { Edit([&](auto& N) { N.Layout.Row = static_cast<int>(V); }); });
        NumberField(
            Details, "Grid column", static_cast<float>(Node->Layout.Column), 0, 63,
            [Edit](float V) { Edit([&](auto& N) { N.Layout.Column = static_cast<int>(V); }); });
        auto Visible = std::make_shared<SCheckBox>();
        Visible->SetText(std::string("Visible"));
        Visible->SetChecked(Node->bVisible);
        Visible->OnChanged = [Edit](bool V) { Edit([&](auto& N) { N.bVisible = V; }); };
        Add(Details, Visible);
        auto Enabled = std::make_shared<SCheckBox>();
        Enabled->SetText(std::string("Enabled"));
        Enabled->SetChecked(Node->bEnabled);
        Enabled->OnChanged = [Edit](bool V) { Edit([&](auto& N) { N.bEnabled = V; }); };
        Add(Details, Enabled);
        TextField(Details, "Text binding (Status / Score)", Node->TextBinding,
                  [Edit](std::string V) { Edit([&](auto& N) { N.TextBinding = std::move(V); }); });
        TextField(Details, "Value binding (Health)", Node->ValueBinding,
                  [Edit](std::string V) { Edit([&](auto& N) { N.ValueBinding = std::move(V); }); });
        TextField(
            Details, "Visibility binding (bool field)", Node->VisibleBinding,
            [Edit](std::string V) { Edit([&](auto& N) { N.VisibleBinding = std::move(V); }); });
        TextField(Details, "Action (Play / Settings / Damage)", Node->Action,
                  [Edit](std::string V) { Edit([&](auto& N) { N.Action = std::move(V); }); });
        TextField(Details, "Localization key", Node->TextKey,
                  [Edit](std::string V) { Edit([&](auto& N) { N.TextKey = std::move(V); }); });
        if (Node->Kind == EWidgetKind::Image)
            TextField(Details, "Image resource (LSG.Checker / icon name)", Node->Image,
                      [Edit](std::string V) { Edit([&](auto& N) { N.Image = std::move(V); }); });
        if (Node->Kind == EWidgetKind::ListView) {
            std::string Text;
            for (const auto& I : Node->Items) {
                if (!Text.empty()) Text += '|';
                Text += I;
            }
            TextField(Details, "List items (separate with |)", Text, [Edit](std::string V) {
                Edit([&](auto& N) {
                    N.Items.clear();
                    std::size_t Start = 0;
                    do {
                        const auto End = V.find('|', Start);
                        N.Items.push_back(V.substr(Start, End - Start));
                        if (End == std::string::npos) break;
                        Start = End + 1;
                    } while (Start <= V.size());
                });
            });
        }
        if (!Node->TextKey.empty()) {
            const auto Locale = Preview.GetLocale();
            std::string Translation = Node->Text;
            if (auto L = Document.Translations.find(Locale); L != Document.Translations.end())
                if (auto T = L->second.find(Node->TextKey); T != L->second.end())
                    Translation = T->second;
            TextField(Details, "Translation for " + Locale, Translation,
                      [this, Locale, Key = Node->TextKey](std::string V) {
                          auto New = Document;
                          New.Translations[Locale][Key] = std::move(V);
                          Commit(std::move(New), true);
                      });
        }
        Add(Details, Button("Add value animation (0 > 1 > 0)", [this, Id] {
                auto New = Document;
                std::string Name = "Animation_" + std::to_string(New.Animations.size() + 1);
                while (std::any_of(New.Animations.begin(), New.Animations.end(),
                                   [&](const auto& A) { return A.Name == Name; }))
                    Name += "_";
                New.Animations.push_back(
                    {Name, Id, EAnimatedProperty::Value, false, {{0, 0}, {1, 1}, {2, 0}}});
                Commit(std::move(New), true);
            }));
    }
    Add(Details, Label("PREVIEW SETTINGS"));
    auto Locale = std::make_shared<SComboBox>();
    Locale->SetOptions({"English", "Hindi", "Arabic", "Chinese"});
    const std::string Locales[] = {"en", "hi", "ar", "zh"};
    for (std::size_t I = 0; I < 4; ++I)
        if (Preview.GetLocale() == Locales[I]) Locale->SetSelectedIndex(I);
    Locale->OnSelectionChanged = [this](std::size_t I) {
        const char* Codes[] = {"en", "hi", "ar", "zh"};
        Preview.SetLocale(Codes[std::min<std::size_t>(I, 3)]);
        bPanelsDirty = true;
    };
    Add(Details, Locale);
    auto Safe = std::make_shared<SCheckBox>();
    Safe->SetText(std::string("Simulate safe zone"));
    Safe->SetChecked(bSafeZone);
    Safe->OnChanged = [this](bool V) { bSafeZone = V; };
    Add(Details, Safe);
    if (!Document.Animations.empty()) {
        Add(Details, Label("ANIMATIONS"));
        AnimationIndex = std::min(AnimationIndex, Document.Animations.size() - 1);
        auto Animations = std::make_shared<SComboBox>();
        std::vector<std::string> Names;
        for (const auto& A : Document.Animations) Names.push_back(A.Name);
        Animations->SetOptions(Names);
        Animations->SetSelectedIndex(AnimationIndex);
        Animations->OnSelectionChanged = [this](std::size_t I) {
            AnimationIndex = I;
            bPanelsDirty = true;
        };
        Add(Details, Animations);
        const auto A = Document.Animations[AnimationIndex];
        auto Property = std::make_shared<SComboBox>();
        Property->SetOptions({"Position X", "Position Y", "Value"});
        Property->SetSelectedIndex(static_cast<std::size_t>(A.Property));
        Property->OnSelectionChanged = [this](std::size_t I) {
            auto New = Document;
            New.Animations[AnimationIndex].Property = static_cast<EAnimatedProperty>(I);
            Commit(std::move(New), true);
        };
        Add(Details, Property);
        Add(Details, Button("Add key at end", [this] {
                auto New = Document;
                auto& Keys = New.Animations[AnimationIndex].Keys;
                if (Keys.size() < 256 && Keys.back().Time < 600)
                    Keys.push_back({std::min(600.0f, Keys.back().Time + 1), Keys.back().Value});
                Commit(std::move(New), true);
            }));
        Add(Details, Button("Remove last key", [this] {
                auto New = Document;
                auto& Keys = New.Animations[AnimationIndex].Keys;
                if (Keys.size() > 1) Keys.pop_back();
                Commit(std::move(New), true);
            }));
        auto Loop = std::make_shared<SCheckBox>();
        Loop->SetText(std::string("Loop animation"));
        Loop->SetChecked(A.bLoop);
        Loop->OnChanged = [this](bool V) {
            auto New = Document;
            New.Animations[AnimationIndex].bLoop = V;
            Commit(std::move(New), true);
        };
        Add(Details, Loop);
        for (std::size_t I = 0; I < A.Keys.size(); ++I) {
            NumberField(
                Details, "Key " + std::to_string(I) + " time", A.Keys[I].Time, 0, 600,
                [this, I](float V) {
                    auto New = Document;
                    New.Animations[AnimationIndex].Keys[I].Time = V;
                    Commit(std::move(New), true);
                },
                .1f);
            NumberField(
                Details, "Key " + std::to_string(I) + " value", A.Keys[I].Value,
                A.Property == EAnimatedProperty::Value ? 0 : -16384,
                A.Property == EAnimatedProperty::Value ? 1 : 16384,
                [this, I](float V) {
                    auto New = Document;
                    New.Animations[AnimationIndex].Keys[I].Value = V;
                    Commit(std::move(New), true);
                },
                .1f);
        }
        Add(Details, Button("Play animation", [this] {
                Preview.PlayAnimation(Document.Animations[AnimationIndex].Name);
            }));
        Add(Details, Button("Pause animation", [this] { Preview.PauseAnimation(); }));
        Add(Details, Button("Stop animation", [this] { Preview.StopAnimation(); }));
        NumberField(
            Details, "Scrub seconds", Preview.GetAnimationTime(), 0, 600,
            [this](float V) {
                if (Preview.GetAnimationTime() == 0)
                    Preview.PlayAnimation(Document.Animations[AnimationIndex].Name);
                Preview.PauseAnimation();
                Preview.SeekAnimation(V);
            },
            .1f);
        Add(Details, Button("Delete animation", [this] {
                auto New = Document;
                New.Animations.erase(New.Animations.begin() +
                                     static_cast<std::ptrdiff_t>(AnimationIndex));
                Commit(std::move(New), true);
            }));
    }
    if (auto Existing = Right->GetContent())
        std::static_pointer_cast<SScrollBox>(Existing)->SetContent(Details);
    else
        Right->SetContent(Scroll(Details));
    bPanelsDirty = false;
}
void FUIDesigner::Frame(FVector2 Size, double Delta, FDrawList& Out) {
    if (bRuntimeDirty) {
        std::string Error;
        check(Preview.SetBlueprint(Document, Error));
        bRuntimeDirty = false;
    }
    if (bPanelsDirty) BuildPanels();
    Preview.Frame(Resolution, bSafeZone ? FMargin(48, 24, 48, 24) : FMargin{}, Delta,
                  Surface->Draw);
    Surface->Selected = Selected;
    Surface->bInteractive = bInteractive;
    Surface->bGraph = bGraph;
    Surface->Invalidate();
    StatusLabel->SetText((bDirty ? "* " : "") + Status);
    Application.Frame(Size, Delta, Out);
}
}  // namespace LSG::UIDesigner
