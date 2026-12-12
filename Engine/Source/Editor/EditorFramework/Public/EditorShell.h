#pragma once

#include "Docking.h"
#include "EditorServices.h"
#include "Transactions.h"

namespace LSG::Editor {
struct FEditorMode {
    std::string Id, Label;
    std::function<LSG::Slate::FWidget()> Toolkit;
    std::function<void()> Enter, Exit;
};
/** Game-thread mode registry; tools register their own toolkit and lifecycle callbacks. */
class FEditorModeManager {
public:
    bool Register(FEditorMode Mode);
    bool Activate(const std::string& Id);
    const std::string& GetActive() const { return Active; }
    const std::map<std::string, FEditorMode>& GetModes() const { return Modes; }
    LSG::Slate::FWidget BuildToolkit() const;
private:
    std::map<std::string, FEditorMode> Modes;
    std::string Active;
};
/** Reusable asset-editor chrome, commands and independent dockable preview/details tabs.
 * Save callbacks and widgets are supplied by the concrete asset editor. */
class FAssetEditorToolkit {
public:
    FAssetEditorToolkit(std::string Name, LSG::Slate::FWidget Preview, LSG::Slate::FWidget Details,
                        std::function<void()> Save);
    LSG::Slate::FWidget GetRoot() const { return Root; }
    std::shared_ptr<LSG::Slate::FTabManager> GetTabs() const { return Tabs; }
    std::shared_ptr<LSG::Slate::FUICommandList> GetCommands() const { return Commands; }
private:
    LSG::Slate::FWidget Root;
    std::shared_ptr<LSG::Slate::FTabManager> Tabs;
    std::shared_ptr<LSG::Slate::FUICommandList> Commands;
};
/** Empty editor frame. World, asset database and gameplay tools belong to later phases. */
class FEditorShell {
public:
    FEditorShell();
    ~FEditorShell();
    FEditorShell(const FEditorShell&) = delete;
    FEditorShell& operator=(const FEditorShell&) = delete;
    LSG::Slate::FSlateApplication& GetApplication();
    std::shared_ptr<LSG::Slate::SDockingWorkspace> GetWorkspace() const;
    std::shared_ptr<LSG::Slate::FTabManager> GetTabs() const;
    std::shared_ptr<LSG::Slate::FUICommandList> GetCommands() const;
    FTransactionManager& GetTransactions();
    FEditorConsole& GetConsole();
    FEditorSettings& GetSettings();
    FEditorModeManager& GetModes();
    void SetStoragePath(std::string Directory);
    void Frame(LSG::Slate::FVector2 Size, double Delta, LSG::Slate::FDrawList& Out);
    /** Adds a registered command to a named menu or Main toolbar; duplicate entries fail. */
    bool ExtendMenu(const std::string& Menu, const std::string& Command);
    bool ExtendToolbar(const std::string& Command);
    bool SetTestValue(int32 Value);
    int32 GetTestValue() const;
    bool Save();
    bool Recover();
    LSG::Slate::FRect GetControlBounds(const std::string& Id) const;
private:
    struct FImpl;
    std::unique_ptr<FImpl> Impl;
};
} // namespace LSG::Editor
