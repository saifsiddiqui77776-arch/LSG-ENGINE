#include "Docking.h"
#include "Controls.h"

namespace LSG::Slate {
namespace {
FWidget Panel(const std::string& Id) {
    auto Column = std::make_shared<SVerticalBox>();
    auto Text = std::make_shared<STextBlock>();
    Text->SetText(std::string(Id == "Viewport" ? "Workspace preview | drag panel tabs" : Id == "Outliner" ? "Scene\n  Camera\n  Light\n  Cube" :
        Id == "Details" ? "Selected: Cube\nLocation  0, 0, 0\nRotation  0, 0, 0\nScale       1, 1, 1" : Id == "ContentDrawer" ? "Content Drawer | panel preview" : "Layout Help | available in every mode"));
    Column->AddSlot(FSlot{.Widget = Text});
    return Column;
}
FDockNode Well(unsigned Id, std::vector<std::string> Tabs) {
    FDockNode Node; Node.Id = Id; Node.Tabs = std::move(Tabs); if (!Node.Tabs.empty()) Node.Active = Node.Tabs.front(); return Node;
}
FEditorLayout Preset(ELayoutPreset Kind, const std::string& Mode) {
    FEditorLayout Result; Result.Mode = Mode; Result.Preset = Kind;
    for (const auto* Id : {"Viewport", "Outliner", "Details", "ContentDrawer", "LayoutHelp"}) Result.Tabs[Id] = {};
    if (Mode == "Asset") { Result.Root = Well(1, {"LayoutHelp"}); Result.Tabs["LayoutHelp"].Placement = ETabPlacement::Docked; return Result; }
    Result.Root = Well(1, {"Viewport"}); Result.Tabs["Viewport"].Placement = ETabPlacement::Docked;
    Result.Tabs["ContentDrawer"].Placement = ETabPlacement::Drawer;
    if (Kind == ELayoutPreset::Phone) {
        Result.Tabs["Outliner"].Placement = ETabPlacement::LeftSide; Result.Tabs["Details"].Placement = ETabPlacement::RightSide;
    } else {
        auto Right = Well(3, {}); Right.bVertical = true; Right.Ratio = .45f; Right.Children = {Well(4, {"Outliner"}), Well(5, {"Details"})};
        Result.Root.Tabs.clear(); Result.Root.Active.clear(); Result.Root.Ratio = .68f; Result.Root.Children = {Well(2, {"Viewport"}), Right};
        Result.Tabs["Outliner"].Placement = Result.Tabs["Details"].Placement = ETabPlacement::Docked;
    }
    return Result;
}
}
FDockingDemo::FDockingDemo() {
    Manager = std::make_shared<FTabManager>();
    auto Surface = std::make_shared<std::weak_ptr<SDockingWorkspace>>();
    for (const auto* Name : {"Viewport", "Outliner", "Details", "ContentDrawer", "LayoutHelp"}) {
        const std::string Id = Name;
        check(Manager->RegisterTab({Id, Id == "ContentDrawer" ? "Content Drawer" : Id == "LayoutHelp" ? "Layout Help" : Id, [Id, Surface]() -> FWidget {
            if (Id != "LayoutHelp") return Panel(Id);
            auto Help = std::make_shared<SVerticalBox>();
            auto Tip = std::make_shared<STextBlock>(); Tip->SetText(std::string("Drag tabs to dock; drop outside a dock area to float.")); Help->AddSlot(FSlot{.Widget = Tip});
            auto Confirm = std::make_shared<SButton>(); Confirm->SetText(std::string("Show modal dialog"));
            Confirm->SetOnClicked([Surface] {
                if (auto W = Surface->lock()) {
                    auto Message = std::make_shared<STextBlock>(); Message->SetText(std::string("Layouts save automatically. Accept to show a toast."));
                    W->ShowModal("Layout confirmation", Message, [Surface](bool bAccepted) { if (auto Window = Surface->lock()) Window->Notify(bAccepted ? "Accepted" : "Canceled"); });
                }
            }); Help->AddSlot(FSlot{.Widget = Confirm}); return Help;
        }, Id == "LayoutHelp"}));
    }
    for (const auto* Mode : {"Level", "Asset"}) for (auto Kind : {ELayoutPreset::Phone, ELayoutPreset::Tablet}) Manager->SetDefaultLayout(Mode, Kind, Preset(Kind, Mode));
    check(Manager->ResetLayout("Level", ELayoutPreset::Tablet));
    Workspace = std::make_shared<SDockingWorkspace>(); *Surface = Workspace; Workspace->Initialize(Manager); Application.SetRoot(Workspace);
    Workspace->Notify("Drag tabs to dock; ... opens tab actions. Window restores closed tabs.", 6);
}
void FDockingDemo::SetStoragePath(std::string Path) {
    StoragePath = std::move(Path);
    if (Manager->RestoreFile(StoragePath)) Workspace->Notify("Editor layout restored");
    SavedRevision = ~0u;
}
void FDockingDemo::Frame(FVector2 Size, double Delta, FDrawList& Out) {
    Application.Frame(Size, Delta, Out);
    if (!StoragePath.empty() && SavedRevision != Manager->GetRevision() && !Application.GetCapture()) {
        if (Manager->SaveFile(StoragePath)) SavedRevision = Manager->GetRevision();
        else if (SavedRevision != Manager->GetRevision()) { Workspace->Notify("Could not save editor layout"); SavedRevision = Manager->GetRevision(); }
    }
}
} // namespace LSG::Slate
