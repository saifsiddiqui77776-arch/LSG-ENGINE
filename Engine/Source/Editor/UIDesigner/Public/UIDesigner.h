#pragma once

#include "GameUI.h"

namespace LSG::UIDesigner {
struct FPlannedTool {
    const char* Name;
    const char* Phases;
};
/** One source for the unavailable-tool labels. No unavailable command has an execution path. */
const std::vector<FPlannedTool>& PlannedTools();
class SDesignerSurface;
class SDesignerWorkspace;
/** Standalone Phase 34 editor; does not depend on the future docking/editor/asset frameworks. */
class FUIDesigner {
   public:
    FUIDesigner();
    ~FUIDesigner();
    FUIDesigner(const FUIDesigner&) = delete;
    FUIDesigner& operator=(const FUIDesigner&) = delete;
    void Frame(Slate::FVector2 Size, double Delta, Slate::FDrawList& Out);
    Slate::FSlateApplication& GetApplication() { return Application; }
    GameUI::FGameUI& GetPreview() { return Preview; }
    const GameUI::FWidgetBlueprint& GetDocument() const { return Document; }
    bool SetDocument(const GameUI::FWidgetBlueprint& Value);
    std::uint32_t GetSelected() const { return Selected; }
    void Select(std::uint32_t Id);
    bool AddWidget(GameUI::EWidgetKind Kind);
    bool UpdateWidget(GameUI::FWidgetNode Node, bool bRecordHistory = true);
    bool DeleteSelected();
    bool ReparentSelected(std::uint32_t Parent);
    bool DuplicateSelected();
    bool Undo();
    bool Redo();
    void SetStoragePath(std::string Path) { StoragePath = std::move(Path); }
    bool Save();
    bool Open();
    bool IsDirty() const;
    const std::string& GetStatus() const { return Status; }
    void SetInteractive(bool bValue);
    bool IsInteractive() const { return bInteractive; }
    void SetResolution(Slate::FVector2 Value);
    Slate::FRect GetSurfaceBounds() const;
    Slate::FRect GetPreviewBounds() const;
    Slate::FRect GetToolBounds(const std::string& Name) const;
    std::size_t GetActionCount() const { return ActionCount; }

   private:
    GameUI::FWidgetBlueprint Document;
    GameUI::FGameUI Preview;
    Slate::FSlateApplication Application;
    std::shared_ptr<Slate::SVerticalBox> Main;
    std::shared_ptr<Slate::SBox> Left, Right;
    std::shared_ptr<SDesignerSurface> Surface;
    std::shared_ptr<SDesignerWorkspace> Workspace;
    std::shared_ptr<Slate::STextBlock> StatusLabel;
    std::vector<std::string> UndoStack, RedoStack;
    std::string StoragePath, SavedJson,
        Status = "Drag widgets to move; drag their lower-right corner to resize";
    std::uint32_t Selected = 1;
    Slate::FVector2 Resolution{1280, 720};
    std::size_t ActionCount = 0, AnimationIndex = 0;
    bool bInteractive = false, bGraph = false, bSafeZone = true, bPanelsDirty = true,
         bRuntimeDirty = true, bDirty = true;
    void BuildPanels();
    void PushHistory();
    void Changed();
    bool Commit(GameUI::FWidgetBlueprint Value, bool bHistory);
    void OnAction(const std::string& Action);
};
}  // namespace LSG::UIDesigner
