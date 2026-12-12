#include "EditorShell.h"
#include "Files/PlatformFile.h"
#include "Reflection/ReflectionMacros.h"
#include "Serialization/ObjectArchive.h"
#include <set>

namespace LSG::Editor {
using namespace LSG::Slate;
namespace {
class LEditorDocument final : public LObject {
    LSG_DECLARE_CLASS(LEditorDocument, LObject)
public:
    int32 TestValue = 10;
};
LSG_BEGIN_REFLECT(LEditorDocument)
LSG_ADD_PROPERTY(TestValue, EPropertyFlags::EditAnywhere);
LSG_END_REFLECT()
LSG_IMPLEMENT_CLASS(LEditorDocument)

FWidget Text(std::string Value) {
    auto W = std::make_shared<STextBlock>(); W->SetText(std::move(Value)); return W;
}
std::shared_ptr<STextBlock> Bound(std::function<std::string()> Value) {
    auto W = std::make_shared<STextBlock>(); W->SetText(TAttribute<std::string>(std::move(Value))); return W;
}
FWidget Scroll(FWidget Content) {
    auto W = std::make_shared<SScrollBox>(); W->SetContent(std::move(Content)); return W;
}
class SCompactButton final : public SButton {
public:
    float Width = 54;
    std::string Icon;
    std::function<bool()> Enabled;
    void Tick(double) override { CheckThread(); if (Enabled) { const bool bValue=Enabled(); if (bValue!=IsEnabled()) SetEnabled(bValue); } }
protected:
    FVector2 ComputeDesiredSize() override { SButton::ComputeDesiredSize(); return {Width, 26}; }
    void OnArrange() override { if (Content) { const auto B=Geometry.Bounds.Inset(FMargin(Icon.empty() ? 4 : 24,2,4,2)); Content->Arrange({B,Geometry.Clip,Geometry.Scale}); } }
    void OnPaint(FDrawList& Out) const override {
        SButton::OnPaint(Out);
        if (!Icon.empty()) Out.push_back({EDrawType::Image,{Geometry.Bounds.X+4,Geometry.Bounds.Y+(Geometry.Bounds.H-16)/2,16,16},Geometry.Clip,
            FSlateStyleSet::Get().Color(IsEnabled() ? "text" : "dimText"),{},Icon});
    }
};
std::shared_ptr<SButton> Button(std::string Label, std::function<void()> Action) {
    auto W = std::make_shared<SCompactButton>(); W->Width = std::max(32.0f, static_cast<float>(Label.size()) * 7 + 14);
    W->SetText(std::move(Label)); W->SetOnClicked(std::move(Action)); return W;
}
FDockNode Well(unsigned Id, std::vector<std::string> Tabs) {
    FDockNode Node; Node.Id = Id; Node.Tabs = std::move(Tabs); if (!Node.Tabs.empty()) Node.Active = Node.Tabs.front(); return Node;
}
class SEmptyViewport final : public SWidget {
public:
    std::string GetTypeName() const override { return "SEmptyEditorViewport"; }
protected:
    FVector2 ComputeDesiredSize() override { return {400,240}; }
    void OnPaint(FDrawList& Out) const override {
        const auto B = Geometry.Bounds;
        AddRect(Out, B, {.055f,.055f,.06f,1});
        for (float X = B.X; X < B.X+B.W; X += 32) AddRect(Out,{X,B.Y,1,B.H},{.10f,.10f,.11f,1});
        for (float Y = B.Y; Y < B.Y+B.H; Y += 32) AddRect(Out,{B.X,Y,B.W,1},{.10f,.10f,.11f,1});
        AddText(Out,{B.X+12,B.Y+10,B.W-24,24},"Perspective    Lit    Show");
        AddText(Out,{B.X+12,B.Y+44,B.W-24,24},"Empty Level");
        AddRect(Out,{B.X+24,B.Y+B.H-24,24,2},{.88f,.25f,.25f,1});
        AddRect(Out,{B.X+24,B.Y+B.H-48,2,24},{.25f,.38f,.88f,1});
    }
};
class SEditorFrame final : public SPanel {
public:
    FWidget Menu, Toolbar, Workspace, Status, CompactMenu;
    std::vector<FWidget> CollapsibleTools;
    void Initialize(FWidget M, FWidget T, FWidget W, FWidget S, FWidget C) {
        ClearSlots(); Menu=std::move(M); Toolbar=std::move(T); Workspace=std::move(W); Status=std::move(S); CompactMenu=std::move(C);
        for (const auto& Child : {Menu,Toolbar,Workspace,Status,CompactMenu}) AddSlot(FSlot{.Widget=Child});
    }
protected:
    FVector2 ComputeDesiredSize() override { return {960,540}; }
    void OnArrange() override {
        const auto B=Geometry.Bounds;
        const bool bNarrow=B.W<720;
        const auto Visibility=[](const FWidget& W,bool bVisible) { const auto V=bVisible ? EVisibility::Visible : EVisibility::Collapsed; if (W->GetVisibility()!=V) W->SetVisibility(V); };
        Visibility(Menu,!bNarrow); Visibility(CompactMenu,bNarrow);
        for (const auto& W : CollapsibleTools) Visibility(W,B.W>=720);
        const float Header = B.H < 180 ? 22.0f : 26.0f;
        ArrangeSlot(FSlot{.Widget=bNarrow ? CompactMenu : Menu},{B.X,B.Y,B.W,Header});
        ArrangeSlot(FSlot{.Widget=Toolbar},{B.X,B.Y+Header,B.W,Header});
        ArrangeSlot(FSlot{.Widget=Workspace},{B.X,B.Y+2*Header,B.W,std::max(0.0f,B.H-2*Header-26)});
        ArrangeSlot(FSlot{.Widget=Status},{B.X,B.Y+B.H-26,B.W,26});
    }
    void OnPaint(FDrawList& Out) const override { AddRect(Out,Geometry.Bounds,FSlateStyleSet::Get().Color("window")); }
};
class SLogRows final : public SWidget {
public:
    std::string Search, Category;
    ELogVerbosity Maximum = ELogVerbosity::Verbose;
    void Refresh() { Seen=~uint64(0); Invalidate(); }
protected:
    bool PollAttributes() override {
        const auto Revision=FEditorLog::Get().GetRevision();
        if (Revision==Seen) return false;
        Seen=Revision; Lines=FEditorLog::Get().Filter(Search,Category,Maximum); return true;
    }
    FVector2 ComputeDesiredSize() override { return {240,std::max(24.0f,static_cast<float>(Lines.size())*20)}; }
    void OnPaint(FDrawList& Out) const override {
        const auto B=Geometry.Bounds;
        for (std::size_t I=0; I<Lines.size(); ++I) {
            const FRect R{B.X,B.Y+static_cast<float>(I)*20,B.W,20};
            if (R.Y+R.H<Geometry.Clip.Y || R.Y>Geometry.Clip.Y+Geometry.Clip.H) continue;
            const auto& L=Lines[I];
            const auto Color=L.Level<=ELogVerbosity::Error ? LSG::Slate::FColor{.95f,.25f,.25f,1} :
                L.Level==ELogVerbosity::Warning ? LSG::Slate::FColor{.91f,.49f,.05f,1} : LSG::Slate::FColor{.88f,.88f,.88f,1};
            AddText(Out,R,L.Category+": "+L.Message,Color); Out.back().Color=Color;
        }
    }
private:
    uint64 Seen=~uint64(0);
    std::vector<FEditorLogLine> Lines;
};
class SOutputLogPanel final : public SPanel {
public:
    FWidget Filters, Rows, Console;
    void Initialize(FWidget F,FWidget R,FWidget C) {
        Filters=std::move(F); Rows=std::move(R); Console=std::move(C);
        for (const auto& W : {Filters,Rows,Console}) AddSlot(FSlot{.Widget=W});
    }
protected:
    FVector2 ComputeDesiredSize() override { return {400,300}; }
    void OnArrange() override {
        const auto B=Geometry.Bounds;
        const float FilterHeight=B.H>=160 ? 40.0f : 0;
        const float ConsoleHeight=std::min(B.H,B.H>=120 ? 68.0f : 40.0f);
        const auto V=FilterHeight>0 ? EVisibility::Visible : EVisibility::Collapsed;
        if (Filters->GetVisibility()!=V) Filters->SetVisibility(V);
        ArrangeSlot(FSlot{.Widget=Filters},{B.X,B.Y,B.W,FilterHeight});
        ArrangeSlot(FSlot{.Widget=Rows},{B.X,B.Y+FilterHeight,B.W,std::max(0.0f,B.H-FilterHeight-ConsoleHeight)});
        ArrangeSlot(FSlot{.Widget=Console},{B.X,B.Y+B.H-ConsoleHeight,B.W,ConsoleHeight});
    }
};
class SLogScroll final : public SScrollBox {
protected:
    void OnArrange() override {
        const auto Revision=FEditorLog::Get().GetRevision();
        const bool bFollow=Revision!=Seen && GetScrollOffset()>=Maximum-4;
        Seen=Revision; Maximum=Content ? std::max(0.0f,Content->GetDesiredSize().Y-Geometry.Bounds.H) : 0;
        if (bFollow) SetScrollOffset(Maximum);
        SScrollBox::OnArrange();
    }
private:
    uint64 Seen=~uint64(0);
    float Maximum=0;
};
class SCategoryFilter final : public SComboBox {
public:
    std::weak_ptr<SLogRows> Rows;
    void Tick(double) override {
        CheckThread(); const auto Revision=FEditorLog::Get().GetRevision(); if (Revision==Seen) return; Seen=Revision;
        auto Current=FEditorLog::Get().Categories(); Current.insert(Current.begin(),"All categories");
        if (Current==Names) return;
        auto W=Rows.lock(); const auto Selected=W ? W->Category : std::string();
        Names=std::move(Current); SetOptions(Names);
        OnSelectionChanged=[this](std::size_t I) { if (auto R=Rows.lock(); R && I<Names.size()) { R->Category=I ? Names[I] : ""; R->Refresh(); } };
        const auto It=std::find(Names.begin()+1,Names.end(),Selected);
        SetSelectedIndex(It==Names.end() ? 0 : static_cast<std::size_t>(It-Names.begin()));
    }
private:
    uint64 Seen=~uint64(0);
    std::vector<std::string> Names;
};
class SModelTextBox final : public SEditableTextBox {
public:
    std::function<std::string()> Read;
protected:
    bool PollAttributes() override {
        const auto Value=Read ? Read() : std::string();
        if (Value!=Last) { Last=Value; SetText(Value); return true; }
        return SEditableTextBox::PollAttributes();
    }
private:
    std::string Last;
};
class SConsoleInput final : public SEditableTextBox {
public:
    FEditorConsole* Console = nullptr;
    FReply OnEvent(const FUIEvent& E) override {
        if (Console && E.Type==EEventType::KeyDown && (E.Key==EKey::Up || E.Key==EKey::Down)) {
            SetText(Console->Navigate(E.Key==EKey::Up ? -1 : 1,GetText())); return FReply::Handled();
        }
        return SEditableTextBox::OnEvent(E);
    }
};
class STestPropertyPanel final : public SPanel {
public:
    FWidget Heading, Value, Actions;
    void Initialize(FWidget H,FWidget V,FWidget A) {
        Heading=std::move(H); Value=std::move(V); Actions=std::move(A);
        for (const auto& W : {Heading,Value,Actions}) AddSlot(FSlot{.Widget=W});
    }
protected:
    FVector2 ComputeDesiredSize() override { return {200,110}; }
    void OnArrange() override {
        const auto B=Geometry.Bounds;
        const float HeadingHeight=B.H>=100 ? 24.0f : 0;
        const auto Visibility=HeadingHeight>0 ? EVisibility::Visible : EVisibility::Collapsed;
        if (Heading->GetVisibility()!=Visibility) Heading->SetVisibility(Visibility);
        const float ActionHeight=std::min(26.0f,B.H/2);
        ArrangeSlot(FSlot{.Widget=Heading},{B.X,B.Y,B.W,HeadingHeight});
        ArrangeSlot(FSlot{.Widget=Value},{B.X,B.Y+HeadingHeight,B.W,std::max(0.0f,B.H-HeadingHeight-ActionHeight)});
        ArrangeSlot(FSlot{.Widget=Actions},{B.X,B.Y+B.H-ActionHeight,B.W,ActionHeight});
    }
};
}
bool FEditorModeManager::Register(FEditorMode Mode) {
    if (Mode.Id.empty() || !Mode.Toolkit || Modes.contains(Mode.Id)) return false;
    Modes.emplace(Mode.Id,std::move(Mode)); return true;
}
bool FEditorModeManager::Activate(const std::string& Id) {
    if (!Modes.contains(Id)) return false;
    if (Active==Id) return true;
    if (!Active.empty() && Modes.at(Active).Exit) Modes.at(Active).Exit();
    Active=Id; if (Modes.at(Id).Enter) Modes.at(Id).Enter(); return true;
}
FWidget FEditorModeManager::BuildToolkit() const { return Active.empty() ? FWidget{} : Modes.at(Active).Toolkit(); }
FAssetEditorToolkit::FAssetEditorToolkit(std::string Name,FWidget Preview,FWidget Details,std::function<void()> Save) {
    Tabs=std::make_shared<FTabManager>(); Commands=std::make_shared<FUICommandList>();
    check(Commands->Register({"Save","Save",{EKey::S,false,true,false},std::move(Save),{}, {}}));
    check(Tabs->RegisterTab({"Preview",std::move(Name),[Preview] { return Preview; },false,"Asset"}));
    check(Tabs->RegisterTab({"Details","Details",[Details] { return Details; },false,"Asset"}));
    FEditorLayout Layout; Layout.Mode="Asset"; Layout.Root=Well(1,{"Preview","Details"});
    Layout.Tabs["Preview"].Placement=Layout.Tabs["Details"].Placement=ETabPlacement::Docked;
    Tabs->SetDefaultLayout("Asset",ELayoutPreset::Tablet,Layout); check(Tabs->ResetLayout("Asset",ELayoutPreset::Tablet));
    auto Workspace=std::make_shared<SDockingWorkspace>(); Workspace->Initialize(Tabs);
    FToolBarBuilder Builder(Commands); Builder.AddToolBarButton("Save");
    auto Column=std::make_shared<SVerticalBox>(); Column->AddSlot(FSlot{.Widget=Builder.Build()});
    Column->AddSlot(FSlot{.Widget=Workspace,.Fill=1}); Root=Column;
}

struct FEditorShell::FImpl {
    FObjectRegistry Registry;
    LEditorDocument* Document=nullptr; // registry-owned
    FTransactionManager Transactions{Registry};
    FEditorConsole Console;
    FEditorSettings Settings;
    FEditorRecovery Recovery;
    FEditorModeManager Modes;
    FSlateApplication Application;
    std::shared_ptr<FTabManager> Tabs=std::make_shared<FTabManager>();
    std::shared_ptr<FUICommandList> Commands=std::make_shared<FUICommandList>();
    std::shared_ptr<SDockingWorkspace> Workspace=std::make_shared<SDockingWorkspace>();
    std::shared_ptr<SEditorFrame> Root=std::make_shared<SEditorFrame>();
    std::shared_ptr<SCompoundWidget> ModeHost=std::make_shared<SCompoundWidget>();
    std::map<std::string,std::vector<std::string>> Menus;
    std::vector<std::string> Toolbar;
    std::map<std::string,std::vector<std::weak_ptr<SWidget>>> Controls;
    std::string Directory;
    unsigned SavedLayout=~0u;
    FImpl();
    void RegisterCommands();
    FWidget Panel(const std::string& Id);
    FWidget SettingsPanel(ESettingScope Scope);
    FWidget ShortcutsPanel();
    FWidget LogPanel();
    FWidget ConsoleRow();
    FWidget CommandButton(const std::string& Name);
    void BuildFrame();
    bool Edit(int32 Value);
    bool Save();
    bool Recover();
    void Notify(const std::string& Message) { Workspace->Notify(Message); FEditorLog::Get().Add("Editor",ELogVerbosity::Display,Message); }
    bool PersistSettings();
};
FEditorShell::FImpl::FImpl() {
    (void)FEditorLog::Get();
    Document=Registry.NewObject<LEditorDocument>(nullptr,LName("EditorDocument"),EObjectFlags::Rooted|EObjectFlags::Transactional);
    const auto Number=[](double Min,double Max) { return [Min,Max](const std::string& S) { double V=0; return LSG::ReflectionText::ParseDouble(S,V) && V>=Min && V<=Max; }; };
    check(Settings.Register({"UiScale","UI scale (100-200%)","Appearance","1","",ESettingScope::Editor,Number(1,2)}));
    check(Settings.Register({"Density","Density: Compact or Touch","Appearance","Touch","",ESettingScope::Editor,[](const auto& S) { return S=="Touch" || S=="Compact"; }}));
    check(Settings.Register({"AutosaveSeconds","Autosave interval (seconds)","Saving","60","",ESettingScope::Editor,Number(5,3600)}));
    check(Settings.Register({"ProjectName","Project name","Project","Untitled","",ESettingScope::Project,[](const auto& S) { return !S.empty() && S.size()<=64; }}));
    for (const auto* Id : {"Selection","Landscape","Foliage","Mesh Paint","Modeling"}) {
        const std::string Name=Id;
        check(Modes.Register({Name,Name,[Name] { return Text(Name+" Mode\n"+(Name=="Selection" ? "Select objects when a world is open." : "Tools register here in their roadmap phase.")); },{}, {}}));
    }
    check(Modes.Activate("Selection")); ModeHost->SetContent(Modes.BuildToolkit());
    RegisterCommands();
    for (const auto* Id : {"Viewport","Outliner","Details","ModeToolkit","ContentDrawer","OutputLog","UndoHistory","Shortcuts","Preferences","ProjectSettings"}) {
        const std::string Name=Id;
        const std::map<std::string,std::string> Titles{{"Viewport","Untitled"},{"OutputLog","Output Log"},{"UndoHistory","Undo History"},{"ModeToolkit","Mode Toolkit"},{"ContentDrawer","Content Drawer"},{"ProjectSettings","Project Settings"}};
        check(Tabs->RegisterTab({Name,Titles.contains(Name) ? Titles.at(Name) : Name,
            [this,Name] { return Panel(Name); },Name!="Viewport"}));
    }
    for (auto Preset : {ELayoutPreset::Phone,ELayoutPreset::Tablet}) {
        FEditorLayout Layout; Layout.Preset=Preset;
        for (const auto& [Id,Definition] : Tabs->GetDefinitions()) { (void)Definition; Layout.Tabs[Id]={}; }
        Layout.Root=Well(1,{"Viewport"}); Layout.Tabs["Viewport"].Placement=ETabPlacement::Docked;
        Layout.Tabs["ContentDrawer"].Placement=ETabPlacement::Drawer;
        Layout.Tabs["ModeToolkit"].Placement=ETabPlacement::LeftSide;
        if (Preset==ELayoutPreset::Phone) {
            Layout.Tabs["Outliner"].Placement=Layout.Tabs["Details"].Placement=ETabPlacement::RightSide;
        } else {
            auto Right=Well(3,{}); Right.bVertical=true; Right.Ratio=.45f; Right.Children={Well(4,{"Outliner"}),Well(5,{"Details"})};
            Layout.Root=Well(1,{}); Layout.Root.Ratio=.72f; Layout.Root.Children={Well(2,{"Viewport"}),Right};
            Layout.Tabs["Outliner"].Placement=Layout.Tabs["Details"].Placement=ETabPlacement::Docked;
        }
        Tabs->SetDefaultLayout("Level",Preset,Layout);
    }
    check(Tabs->ResetLayout("Level",ELayoutPreset::Tablet)); Workspace->Initialize(Tabs); Workspace->SetEmbedded(true);
    BuildFrame(); Application.SetRoot(Root); Application.SetCommands(Commands);
    Notify("Editor ready");
}
void FEditorShell::FImpl::RegisterCommands() {
    const auto Add=[this](std::string Id,std::string Label,FInputChord Chord,std::function<void()> Run,std::function<bool()> Enabled={}) {
        check(Commands->Register({std::move(Id),std::move(Label),Chord,std::move(Run),std::move(Enabled),{}}));
    };
    Add("Save","Save",{EKey::S,false,true,false},[this] { Save(); });
    Add("SaveAll","Save All",{EKey::S,true,true,false},[this] { Save(); });
    Add("Undo","Undo",{EKey::Z,false,true,false},[this] { Transactions.Undo(); },[this] { return Transactions.CanUndo(); });
    Add("Redo","Redo",{EKey::Y,false,true,false},[this] { Transactions.Redo(); },[this] { return Transactions.CanRedo(); });
    for (const auto* Tab : {"OutputLog","UndoHistory","Shortcuts","Preferences","ProjectSettings","Outliner","Details","ModeToolkit","ContentDrawer"}) {
        const std::string Id=Tab; Add(Id,Id,{},[this,Id] { Workspace->ShowPanel(Id); });
    }
    Add("Increment","Test +",{},[this] { Edit(Document->TestValue+1); });
    Add("Decrement","Test -",{},[this] { Edit(Document->TestValue-1); });
    Add("Autosave","Autosave now",{},[this] { Notify(Recovery.Backup(Registry) ? "Recovery snapshot saved" : "Autosave failed"); });
    Add("ResetLayout","Reset layout",{},[this] { Tabs->ResetLayout("Level",Tabs->GetLayout().Preset); });
    Add("About","About LSG ENGINE",{EKey::F1},[this] { Workspace->ShowModal("LSG ENGINE",Text("Original mobile editor\nEditor shell and framework")); });
    for (const auto* Id : {"Quick Add","Blueprints","Cinematics","Play","Pause","Step","Stop","Eject","Launch","Platforms","Build","Select","Actor"})
        Add(Id,Id,{},[]{},[]{ return false; });
    Menus={{"File",{"Save","SaveAll","Autosave","ProjectSettings"}}, {"Edit",{"Undo","Redo","UndoHistory","Shortcuts","Preferences"}},
        {"Window",{"Outliner","Details","ModeToolkit","ContentDrawer","OutputLog","UndoHistory","Shortcuts","ResetLayout"}}, {"Tools",{"Preferences","ProjectSettings"}},
        {"Build",{"Build"}}, {"Select",{"Select"}}, {"Actor",{"Actor"}}, {"Help",{"About"}}};
    Toolbar={"Save","SaveAll","Quick Add","Blueprints","Cinematics","Play","Pause","Stop","Platforms","Preferences"};
}
FWidget FEditorShell::FImpl::CommandButton(const std::string& Name) {
    auto W=Button(Commands->Find(Name)->Label,[this,Name] { Commands->Execute(Name); });
    const std::map<std::string,std::string> Icons{{"Save","Save"},{"SaveAll","Save"},{"Quick Add","Add"},{"Play","Play"},{"Stop","Stop"},{"Preferences","Settings"}};
    if (const auto It=Icons.find(Name); It!=Icons.end()) { auto Compact=std::static_pointer_cast<SCompactButton>(W); Compact->Icon=It->second; Compact->Width+=20; }
    // Enabled state is polled without binding mutable pointers into the command vector.
    std::static_pointer_cast<SCompactButton>(W)->Enabled=[this,Name] { const auto* C=Commands->Find(Name); return C && (!C->CanExecute || C->CanExecute()); };
    std::erase_if(Controls[Name],[](const auto& Weak) { return Weak.expired(); });
    Controls[Name].push_back(W); return W;
}
void FEditorShell::FImpl::BuildFrame() {
    Root->CollapsibleTools.clear();
    auto Menu=std::make_shared<SHorizontalBox>();
    auto Compact=std::make_shared<SHorizontalBox>(); auto CompactPopup=std::make_shared<SComboButton>();
    auto CompactItems=std::make_shared<SVerticalBox>();
    for (const auto* Id : {"File","Edit","Window","Tools","Build","Select","Actor","Help"}) {
        auto Popup=std::make_shared<SComboButton>(); auto Items=std::make_shared<SVerticalBox>();
        for (const auto& Name : Menus[Id]) {
            auto W=CommandButton(Name); const std::weak_ptr<SComboButton> Weak=Popup;
            std::static_pointer_cast<SButton>(W)->SetOnClicked([this,Name,Weak] { if (auto P=Weak.lock()) P->SetOpen(false); Commands->Execute(Name); });
            Items->AddSlot(FSlot{.Widget=W});
            auto CompactAction=Button(std::string(Id)+" / "+Commands->Find(Name)->Label,[this,Name,WeakCompact=std::weak_ptr<SComboButton>(CompactPopup)] { if (auto P=WeakCompact.lock()) P->SetOpen(false); Commands->Execute(Name); });
            std::static_pointer_cast<SCompactButton>(CompactAction)->Enabled=[this,Name] { const auto* C=Commands->Find(Name); return C && (!C->CanExecute || C->CanExecute()); };
            CompactItems->AddSlot(FSlot{.Widget=CompactAction});
        }
        Popup->Initialize(Id,Scroll(Items)); Menu->AddSlot(FSlot{.Widget=Popup}); Controls[std::string("Menu.")+Id]={Popup};
    }
    Menu->AddSlot(FSlot{.Widget=Bound([this] { return Settings.Get("ProjectName"); }),.Horizontal=EAlignment::End,.Fill=1});
    CompactPopup->Initialize("Menu",Scroll(CompactItems)); Controls["Menu.Compact"]={CompactPopup}; Compact->AddSlot(FSlot{.Widget=CompactPopup});
    Compact->AddSlot(FSlot{.Widget=Bound([this] { return Settings.Get("ProjectName"); }),.Horizontal=EAlignment::End,.Fill=1});
    auto Tools=std::make_shared<SHorizontalBox>();
    Tools->AddSlot(FSlot{.Widget=CommandButton("Save")}); auto SaveAll=CommandButton("SaveAll"); Tools->AddSlot(FSlot{.Widget=SaveAll}); Root->CollapsibleTools.push_back(SaveAll);
    auto Mode=std::make_shared<SComboBox>(); std::vector<std::string> ModeIds;
    for (const auto& [Id,M] : Modes.GetModes()) { (void)M; ModeIds.push_back(Id); }
    Mode->SetOptions(ModeIds); const auto Active=std::find(ModeIds.begin(),ModeIds.end(),Modes.GetActive());
    Mode->SetSelectedIndex(static_cast<std::size_t>(Active-ModeIds.begin()));
    Mode->OnSelectionChanged=[this,ModeIds](std::size_t Index) { if (Index<ModeIds.size() && Modes.Activate(ModeIds[Index])) { ModeHost->SetContent(Modes.BuildToolkit()); Workspace->ShowPanel("ModeToolkit"); Notify(ModeIds[Index]+" Mode"); } };
    Tools->AddSlot(FSlot{.Widget=Mode}); Controls["Mode"]={Mode};
    // Overflow keeps every toolbar action reachable on narrow phone viewports.
    for (const auto* Name : {"Quick Add","Play","Stop"}) { auto W=CommandButton(Name); Tools->AddSlot(FSlot{.Widget=W}); Root->CollapsibleTools.push_back(W); }
    auto More=std::make_shared<SComboButton>(); auto Extra=std::make_shared<SVerticalBox>();
    for (const auto& Name : Toolbar) if (Name!="Save" && Name!="SaveAll" && Name!="Quick Add" && Name!="Play" && Name!="Stop") Extra->AddSlot(FSlot{.Widget=CommandButton(Name)});
    for (const auto* Name : {"SaveAll","Quick Add","Play","Stop","Pause","Step","Eject","Launch"}) Extra->AddSlot(FSlot{.Widget=CommandButton(Name)});
    More->Initialize("...",Scroll(Extra)); Controls["Toolbar.More"]={More}; Tools->AddSlot(FSlot{.Widget=More});
    Tools->AddSlot(FSlot{.Widget=Bound([this] { return "Untitled"+std::string(Transactions.IsDirty() ? " *" : ""); }),.Fill=1});
    auto SettingsMenu=std::make_shared<SComboButton>(); auto SettingsItems=std::make_shared<SVerticalBox>();
    for (const auto* Id : {"Preferences","ProjectSettings","Shortcuts"}) SettingsItems->AddSlot(FSlot{.Widget=CommandButton(Id)});
    SettingsMenu->Initialize("Settings",Scroll(SettingsItems)); Controls["Toolbar.Settings"]={SettingsMenu}; Tools->AddSlot(FSlot{.Widget=SettingsMenu});
    auto Status=std::make_shared<SHorizontalBox>();
    auto Drawer=Button("Content Drawer",[this] { Workspace->TogglePanel("ContentDrawer"); }); Controls["ContentDrawer"].push_back(Drawer);
    Status->AddSlot(FSlot{.Widget=Drawer}); Status->AddSlot(FSlot{.Widget=Button("Output Log",[this] { Tabs->OpenTab("OutputLog"); })});
    auto Cmd=Button("Cmd",[this] { Tabs->OpenTab("OutputLog"); }); Controls["Cmd"]={Cmd};
    Status->AddSlot(FSlot{.Widget=Cmd});
    Status->AddSlot(FSlot{.Widget=Bound([this] { return std::string("Trace | DDC idle | ")+(Transactions.IsDirty() ? "1 Unsaved" : "All Saved")+" | Revision Control"; }),.Fill=1});
    Root->Initialize(Menu,Tools,Workspace,Status,Compact);
}
FWidget FEditorShell::FImpl::ConsoleRow() {
    auto Column=std::make_shared<SVerticalBox>(); auto Row=std::make_shared<SHorizontalBox>();
    auto Input=std::make_shared<SConsoleInput>(); Input->Console=&Console; Input->SetText(std::string()); Controls["Console"]={Input};
    const std::weak_ptr<SConsoleInput> Weak=Input;
    const auto Run=[this,Weak] { if (auto W=Weak.lock()) { Console.Execute(W->GetText()); W->SetText(std::string()); if (!Directory.empty()) Console.Save(Directory+"/Console.ini"); } };
    Input->OnCommitted=[Run](const std::string&) { Run(); };
    Row->AddSlot(FSlot{.Widget=Input,.Fill=1}); auto RunButton=Button("Run",Run); Controls["Run"]={RunButton}; Row->AddSlot(FSlot{.Widget=RunButton});
    Row->AddSlot(FSlot{.Widget=Button("Complete",[this,Weak] { if (auto W=Weak.lock()) { const auto Names=Console.Complete(W->GetText()); if (!Names.empty()) W->SetText(Names.front()); } })});
    Row->AddSlot(FSlot{.Widget=Button("Prev",[this,Weak] { if (auto W=Weak.lock()) W->SetText(Console.Navigate(-1,W->GetText())); })});
    Row->AddSlot(FSlot{.Widget=Button("Next",[this,Weak] { if (auto W=Weak.lock()) W->SetText(Console.Navigate(1,W->GetText())); })});
    Column->AddSlot(FSlot{.Widget=Row});
    Column->AddSlot(FSlot{.Widget=Bound([this,Weak] { std::string Result="Enter Console Command"; if (auto W=Weak.lock(); W && !W->GetText().empty()) { Result.clear(); for (const auto& N : Console.Complete(W->GetText())) { if (Result.size()>160) break; Result+=N+"  "; } } return Result; })});
    return Column;
}
FWidget FEditorShell::FImpl::LogPanel() {
    auto Column=std::make_shared<SOutputLogPanel>(); auto Row=std::make_shared<SHorizontalBox>();
    auto Lines=std::make_shared<SLogRows>(); const std::weak_ptr<SLogRows> Weak=Lines;
    auto Search=std::make_shared<SSearchBox>(); Search->OnChanged=[Weak](const auto& S) { if (auto W=Weak.lock()) { W->Search=S; W->Refresh(); } };
    Row->AddSlot(FSlot{.Widget=Search,.Fill=1});
    auto Category=std::make_shared<SCategoryFilter>(); Category->Rows=Lines; Category->Tick(0);
    Row->AddSlot(FSlot{.Widget=Category});
    auto Level=std::make_shared<SComboBox>(); Level->SetOptions({"All levels","Warnings + Errors","Errors"});
    Level->OnSelectionChanged=[Weak](std::size_t I) { if (auto W=Weak.lock()) { W->Maximum=I==0 ? ELogVerbosity::Verbose : I==1 ? ELogVerbosity::Warning : ELogVerbosity::Error; W->Refresh(); } };
    Row->AddSlot(FSlot{.Widget=Level});
    auto LogScroll=std::make_shared<SLogScroll>(); LogScroll->SetContent(Lines);
    Column->Initialize(Row,LogScroll,ConsoleRow()); return Column;
}
FWidget FEditorShell::FImpl::SettingsPanel(ESettingScope Scope) {
    auto Column=std::make_shared<SVerticalBox>();
    std::vector<std::pair<std::string,std::weak_ptr<SEditableTextBox>>> Inputs;
    for (const auto& [Id,S] : Settings.GetAll()) if (S.Scope==Scope) {
        Column->AddSlot(FSlot{.Widget=Text(S.Category+" / "+S.Label)});
        auto Input=std::make_shared<SModelTextBox>(); Input->Read=[this,Id] { return Settings.Get(Id); }; Input->SetText(S.Value);
        Input->OnCommitted=[this,Id](const auto& Value) { if (!Settings.Set(Id,Value)) { Notify("Invalid setting: "+Id); return; } Notify(PersistSettings() ? "Settings saved" : "Could not save settings"); };
        Column->AddSlot(FSlot{.Widget=Input}); Inputs.emplace_back(Id,Input); Controls["Setting."+Id]={Input};
    }
    auto SaveSettings=Button("Save settings",[this,Inputs] {
        auto Parsed=Settings;
        for (const auto& [Id,Weak] : Inputs) if (auto W=Weak.lock()) if (!Parsed.Set(Id,W->GetText())) { Notify("Invalid setting: "+Id); return; }
        Settings=std::move(Parsed); Notify(PersistSettings() ? "Settings saved" : "Could not save settings");
    }); Controls[Scope==ESettingScope::Editor ? "SavePreferences" : "SaveProjectSettings"]={SaveSettings};
    Column->AddSlot(FSlot{.Widget=SaveSettings});
    return Scroll(Column);
}
FWidget FEditorShell::FImpl::ShortcutsPanel() {
    auto Column=std::make_shared<SVerticalBox>(); Column->AddSlot(FSlot{.Widget=Text("Type Ctrl+Z, Ctrl+Shift+S, F1 or None; Enter applies.")});
    for (const auto& C : Commands->GetCommands()) {
        Column->AddSlot(FSlot{.Widget=Text(C.Label)}); auto Input=std::make_shared<SEditableTextBox>(); Input->SetText(FormatChord(C.Chord));
        Input->OnCommitted=[this,Id=C.Name](const std::string& Value) { FInputChord Chord; if (!ParseChord(Value,Chord) || !Commands->Rebind(Id,Chord)) { Notify("Invalid or conflicting shortcut"); return; } Notify(Directory.empty() || SaveShortcuts(Directory+"/Shortcuts.ini",*Commands) ? "Shortcut updated" : "Shortcut save failed"); };
        Column->AddSlot(FSlot{.Widget=Input});
    }
    return Scroll(Column);
}
FWidget FEditorShell::FImpl::Panel(const std::string& Id) {
    if (Id=="Viewport") return std::make_shared<SEmptyViewport>();
    if (Id=="ModeToolkit") return ModeHost;
    if (Id=="OutputLog") return LogPanel();
    if (Id=="Preferences") return SettingsPanel(ESettingScope::Editor);
    if (Id=="ProjectSettings") return SettingsPanel(ESettingScope::Project);
    if (Id=="Shortcuts") return ShortcutsPanel();
    if (Id=="UndoHistory") return Scroll(Bound([this] {
        std::string Value="Undo History\n"; const auto History=Transactions.GetHistory();
        for (std::size_t I=0; I<History.size(); ++I) Value+=(I<Transactions.GetCursor() ? "  " : "(undone) ")+History[I]+"\n";
        return Value;
    }));
    if (Id=="Outliner") { auto Column=std::make_shared<SVerticalBox>(); Column->AddSlot(FSlot{.Widget=std::make_shared<SSearchBox>()}); Column->AddSlot(FSlot{.Widget=Text("Item Label               Type\n\nEmpty Level\n\n0 actors (0 selected)")}); return Column; }
    if (Id=="Details") {
        auto Column=std::make_shared<STestPropertyPanel>();
        auto ValueRow=std::make_shared<SHorizontalBox>();
        ValueRow->AddSlot(FSlot{.Widget=Bound([this] { return "Value: "+std::to_string(Document->TestValue); })});
        auto Input=std::make_shared<SModelTextBox>(); Input->Read=[this] { return std::to_string(Document->TestValue); }; Input->SetText(std::to_string(Document->TestValue));
        Input->OnCommitted=[this](const std::string& Value) { int64 Parsed=0; if (LSG::ReflectionText::ParseInt(Value,Parsed) && Parsed>=-1000000 && Parsed<=1000000) Edit(static_cast<int32>(Parsed)); else Notify("Enter a whole number between -1000000 and 1000000"); };
        ValueRow->AddSlot(FSlot{.Widget=Input,.Fill=1}); Controls["TestProperty"]={Input};
        auto Actions=std::make_shared<SHorizontalBox>();
        for (const auto* Name : {"Decrement","Increment","Undo","Redo"}) Actions->AddSlot(FSlot{.Widget=CommandButton(Name)});
        Column->Initialize(Text("Framework test property"),ValueRow,Actions);
        return Column;
    }
    return Text("Content Drawer\nNo assets in this project.");
}
bool FEditorShell::FImpl::Edit(int32 Value) {
    if (Value<-1000000 || Value>1000000) return false;
    FScopedTransaction Transaction(Transactions,"Edit TestValue");
    if (!Document->Modify()) return false;
    Document->TestValue=Value; return true;
}
bool FEditorShell::FImpl::Save() {
    if (Directory.empty()) { Notify("No project storage configured"); return false; }
    LString Error;
    if (!FBinaryObjectArchive::SaveFile((Directory+"/EditorDocument.lasset").c_str(),Registry,Error)) { Notify("Save failed: "+std::string(*Error)); return false; }
    Transactions.MarkSaved(); Recovery.Discard(); Notify("All changes saved"); return true;
}
bool FEditorShell::FImpl::Recover() {
    FObjectRegistry Staged;
    if (!Recovery.Restore(Staged)) { Notify("Recovery file could not be loaded"); return false; }
    auto* Object=Staged.FindObject("EditorDocument");
    if (!Object || Object->GetClass()!=Document->GetClass() || !Edit(static_cast<LEditorDocument*>(Object)->TestValue)) return false;
    Notify("Unsaved document recovered"); return true;
}
bool FEditorShell::FImpl::PersistSettings() {
    double Scale=1; LSG::ReflectionText::ParseDouble(Settings.Get("UiScale"),Scale);
    FSlateStyleSet::Get().SetScale(static_cast<float>(Scale));
    FSlateStyleSet::Get().SetDensity(Settings.Get("Density")=="Touch" ? ESlateDensity::Touch : ESlateDensity::Compact);
    return Directory.empty() || (Settings.Save(Directory+"/EditorPreferences.ini",ESettingScope::Editor) && Settings.Save(Directory+"/ProjectSettings.ini",ESettingScope::Project));
}
FEditorShell::FEditorShell() : Impl(std::make_unique<FImpl>()) {}
FEditorShell::~FEditorShell() = default;
FSlateApplication& FEditorShell::GetApplication() { return Impl->Application; }
std::shared_ptr<SDockingWorkspace> FEditorShell::GetWorkspace() const { return Impl->Workspace; }
std::shared_ptr<FTabManager> FEditorShell::GetTabs() const { return Impl->Tabs; }
std::shared_ptr<FUICommandList> FEditorShell::GetCommands() const { return Impl->Commands; }
FTransactionManager& FEditorShell::GetTransactions() { return Impl->Transactions; }
FEditorConsole& FEditorShell::GetConsole() { return Impl->Console; }
FEditorSettings& FEditorShell::GetSettings() { return Impl->Settings; }
FEditorModeManager& FEditorShell::GetModes() { return Impl->Modes; }
bool FEditorShell::SetTestValue(int32 Value) { return Impl->Edit(Value); }
int32 FEditorShell::GetTestValue() const { return Impl->Document->TestValue; }
bool FEditorShell::Save() { return Impl->Save(); }
bool FEditorShell::Recover() { return Impl->Recover(); }
void FEditorShell::SetStoragePath(std::string Directory) {
    auto& I=*Impl; I.Directory=std::move(Directory); if (I.Directory.empty()) return;
    I.Recovery.SetDirectory(I.Directory);
    FObjectRegistry Staged; LString Error;
    if (FBinaryObjectArchive::LoadFile((I.Directory+"/EditorDocument.lasset").c_str(),Staged,Error)) {
        if (auto* Object=Staged.FindObject("EditorDocument"); Object && Object->GetClass()==I.Document->GetClass()) I.Document->TestValue=static_cast<LEditorDocument*>(Object)->TestValue;
    }
    I.Settings.Load(I.Directory+"/EditorPreferences.ini",ESettingScope::Editor); I.Settings.Load(I.Directory+"/ProjectSettings.ini",ESettingScope::Project);
    I.PersistSettings(); LoadShortcuts(I.Directory+"/Shortcuts.ini",*I.Commands); I.Console.Load(I.Directory+"/Console.ini");
    I.Tabs->RestoreFile(I.Directory+"/EditorShellLayout.json");
    I.Workspace->Initialize(I.Tabs);
    if (I.Recovery.HasRecovery()) {
        I.Workspace->ShowModal("Recover unsaved changes?",Text("A recovery snapshot is available. Accept restores it; Cancel discards it."),[this](bool bAccept) { if (bAccept) Impl->Recover(); else Impl->Recovery.Discard(); });
    }
}
void FEditorShell::Frame(FVector2 Size,double Delta,FDrawList& Out) {
    auto& I=*Impl;
    double Interval=60; LSG::ReflectionText::ParseDouble(I.Settings.Get("AutosaveSeconds"),Interval);
    if (I.Recovery.Tick(Delta,Interval,I.Transactions.IsDirty(),I.Registry)) I.Notify("Autosaved recovery snapshot");
    I.Application.Frame(Size,Delta,Out);
    if (!I.Directory.empty() && I.SavedLayout!=I.Tabs->GetRevision() && !I.Application.GetCapture()) {
        if (I.Tabs->SaveFile(I.Directory+"/EditorShellLayout.json")) I.SavedLayout=I.Tabs->GetRevision();
    }
}
bool FEditorShell::ExtendMenu(const std::string& Menu,const std::string& Command) {
    auto& I=*Impl; const auto It=I.Menus.find(Menu);
    if (It==I.Menus.end() || !I.Commands->Find(Command) || std::find(It->second.begin(),It->second.end(),Command)!=It->second.end()) return false;
    It->second.push_back(Command); I.BuildFrame(); return true;
}
bool FEditorShell::ExtendToolbar(const std::string& Command) {
    auto& I=*Impl;
    if (!I.Commands->Find(Command) || std::find(I.Toolbar.begin(),I.Toolbar.end(),Command)!=I.Toolbar.end()) return false;
    I.Toolbar.push_back(Command); I.BuildFrame(); return true;
}
FRect FEditorShell::GetControlBounds(const std::string& Id) const {
    const auto It=Impl->Controls.find(Id);
    if (It!=Impl->Controls.end()) for (auto Candidate=It->second.rbegin(); Candidate!=It->second.rend(); ++Candidate) if (auto W=Candidate->lock()) {
        bool bVisible=true;
        for (auto P=W; P; P=P->GetParent()) if (P->GetVisibility()==EVisibility::Hidden || P->GetVisibility()==EVisibility::Collapsed) { bVisible=false; break; }
        const auto B=W->GetGeometry().Bounds.Intersect(W->GetGeometry().Clip);
        if (bVisible && B.W>0 && B.H>0) return B;
    }
    return {};
}
} // namespace LSG::Editor
