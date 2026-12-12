#pragma once

#include "Application.h"
#include <map>

namespace LSG::Slate {
enum class EDockEdge { Center, Left, Right, Top, Bottom };
enum class ELayoutPreset { Phone, Tablet };
enum class ETabPlacement { Docked, Floating, LeftSide, RightSide, Drawer, Closed };

/** A factory is evaluated once per workspace; nomad tabs can be opened by any mode. */
struct FTabDefinition {
    std::string Id, Title;
    std::function<FWidget()> Spawn;
    bool bNomad = false;
    std::string Mode = "Level";
};
struct FDockNode {
    unsigned Id = 0;
    bool bVertical = false;
    float Ratio = .65f;
    std::vector<std::string> Tabs;
    std::string Active;
    std::vector<FDockNode> Children;
};
struct FTabLocation {
    ETabPlacement Placement = ETabPlacement::Closed;
    FRect Bounds{80, 50, 280, 180};
};
struct FEditorLayout {
    FDockNode Root;
    std::map<std::string, FTabLocation> Tabs;
    std::vector<std::string> FloatingOrder;
    std::string Mode = "Level";
    ELayoutPreset Preset = ELayoutPreset::Phone;
};

/** Game-thread layout model. Mutations are validated before publishing a new revision. */
class FTabManager {
public:
    bool RegisterTab(FTabDefinition Definition);
    const std::map<std::string, FTabDefinition>& GetDefinitions() const { return Definitions; }
    const FEditorLayout& GetLayout() const { return Layout; }
    unsigned GetRevision() const { return Revision; }
    void SetDefaultLayout(std::string Mode, ELayoutPreset Preset, FEditorLayout Value);
    bool ResetLayout(const std::string& Mode, ELayoutPreset Preset);
    bool OpenTab(const std::string& Id);
    bool CloseTab(const std::string& Id);
    bool ActivateTab(const std::string& Id);
    bool DockTab(const std::string& Id, unsigned Target, EDockEdge Edge);
    bool FloatTab(const std::string& Id, FRect Bounds);
    bool SetPlacement(const std::string& Id, ETabPlacement Placement);
    bool SetFloatingBounds(const std::string& Id, FRect Bounds);
    bool SetSplitRatio(unsigned Node, float Ratio);
    /** Versioned, bounded JSON; malformed/unknown/duplicate tabs leave the old layout intact. */
    std::string SaveJson() const;
    bool RestoreJson(const std::string& Text);
    bool SaveFile(const std::string& Path) const;
    bool RestoreFile(const std::string& Path);
private:
    std::thread::id OwnerThread = std::this_thread::get_id();
    void CheckThread() const { check(OwnerThread == std::this_thread::get_id()); }
    std::map<std::string, FTabDefinition> Definitions;
    std::map<std::string, FEditorLayout> Defaults;
    FEditorLayout Layout;
    unsigned Revision = 0;
    bool Publish(FEditorLayout Value);
    bool Validate(const FEditorLayout& Value) const;
};

/** In-app docking surface: tabs, split handles, floating windows, side panels and drawer. */
class SDockingWorkspace : public SWidget {
public:
    void Initialize(std::shared_ptr<FTabManager> InManager);
    std::shared_ptr<FTabManager> GetManager() const { return Manager; }
    std::vector<FWidget> GetChildren() const override { return Children; }
    FWidget GetModalRoot() const override { return ModalContent; }
    bool IsFocusable() const override { return true; }
    std::string GetTypeName() const override { return "SDockingWorkspace"; }
    FReply OnPreviewEvent(const FUIEvent& Event) override { return HandleEvent(Event); }
    FReply OnEvent(const FUIEvent& Event) override { return HandleEvent(Event); }
    void Tick(double Delta) override { TickNotifications(Delta); }
    /** Dialogs block underlying pointer, keyboard and focus navigation until dismissed. */
    bool ShowModal(std::string Title, FWidget Content, std::function<void(bool)> Result = {});
    void DismissModal(bool bAccepted);
    void Notify(std::string Text, double Seconds = 3);
    bool IsModalOpen() const { return !ModalTitle.empty(); }
    std::size_t GetToastCount() const { return Toasts.size(); }
    FRect GetTabBounds(const std::string& Id) const;
    FRect GetContentBounds(const std::string& Id) const;
    FRect GetWindowMenuBounds() const { return WindowButton; }
    void TogglePanel(const std::string& Id);
    /** Opens a side/drawer panel without toggling an already open one closed. */
    void ShowPanel(const std::string& Id);
    /** Embedded editor chrome supplies its own Window menu and Content Drawer button. */
    void SetEmbedded(bool bValue) { CheckThread(); bEmbedded=bValue; bWindowMenu=false; Invalidate(); }
protected:
    FVector2 ComputeDesiredSize() override { return {640, 360}; }
    void OnArrange() override { ArrangeWorkspace(); }
    void OnPaint(FDrawList& Out) const override { PaintWorkspace(Out); }
    bool PollAttributes() override { return PollModel(); }
private:
    struct FChrome {
        FRect Bounds;
        std::string Tab, Text;
        unsigned Node = 0;
        int Kind = 0;
    };
    struct FToast { std::string Text; double Remaining; };
    std::shared_ptr<FTabManager> Manager;
    std::map<std::string, FWidget> Hosts;
    std::vector<FWidget> Children;
    std::vector<FChrome> Chrome;
    std::vector<std::pair<unsigned, FRect>> Areas;
    std::map<std::string, FRect> TabBounds, ContentBounds;
    FWidget Layer, ModalContent;
    std::string ModalTitle, OpenPanel, ContextTab, DragTab;
    std::vector<FToast> Toasts;
    std::function<void(bool)> ModalResult;
    unsigned SeenRevision = ~0u, DragNode = 0;
    int DragKind = 0;
    FVector2 DragStart{}, LastPointer{};
    FRect WindowButton{}, MenuBounds{}, ModalBounds{}, DragBounds{}, SplitBounds{};
    bool bWindowMenu = false, bDragging = false;
    bool bEmbedded = false;
    float MenuOffset = 0, MenuStartOffset = 0;
    int MenuPressedRow = -1;
    bool bMenuPointer = false;
    float SplitStartRatio = .5f;
    bool PollModel();
    void ArrangeWorkspace();
    void ArrangeNode(const FDockNode& Node, FRect Bounds);
    void PlaceContent(const std::string& Id, FRect Bounds);
    void PaintWorkspace(FDrawList& Out) const;
    void PaintLayer(FDrawList& Out) const;
    FReply HandleEvent(const FUIEvent& Event);
    void TickNotifications(double Delta);
    void OpenContext(const std::string& Id);
    bool IsChromeExposed(const FChrome& Item, FVector2 Position) const;
    void ActivateMenuRow(std::size_t Row);
};

/** Phase 10 acceptance workspace; content is deliberately limited to layout sample panels. */
class FDockingDemo {
public:
    FDockingDemo();
    FSlateApplication& GetApplication() { return Application; }
    std::shared_ptr<SDockingWorkspace> GetWorkspace() const { return Workspace; }
    std::shared_ptr<FTabManager> GetManager() const { return Manager; }
    void Frame(FVector2 Size, double Delta, FDrawList& Out);
    void SetStoragePath(std::string Path);
private:
    FSlateApplication Application;
    std::shared_ptr<FTabManager> Manager;
    std::shared_ptr<SDockingWorkspace> Workspace;
    std::string StoragePath;
    unsigned SavedRevision = 0;
};
} // namespace LSG::Slate
