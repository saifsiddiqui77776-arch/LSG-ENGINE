#include <gtest/gtest.h>
#include "EditorShell.h"
#include "Console/ConsoleManager.h"
#include "Files/PlatformFile.h"
#include "Reflection/ReflectionMacros.h"
#include <thread>

using namespace LSG::Editor;
using namespace LSG::Slate;
namespace {
class LHistoryNode final : public LObject {
    LSG_DECLARE_CLASS(LHistoryNode,LObject)
public:
    int32 Value=7;
    LString Label="Original";
    TArray<int32> Numbers;
    LObject* Reference=nullptr;
};
LSG_BEGIN_REFLECT(LHistoryNode)
LSG_ADD_PROPERTY(Value,EPropertyFlags::EditAnywhere);
LSG_ADD_PROPERTY(Label,EPropertyFlags::Transient);
LSG_ADD_PROPERTY(Numbers,EPropertyFlags::EditAnywhere);
LSG_ADD_PROPERTY(Reference,EPropertyFlags::EditAnywhere);
LSG_END_REFLECT()
LSG_IMPLEMENT_CLASS(LHistoryNode)
struct FTempDirectory {
    LString Path=FPlatformFile::CombinePaths(FPlatformFile::GetTempDirectory(),FGuid::NewGuid().ToString());
    FTempDirectory() { EXPECT_TRUE(FPlatformFile::CreateDirectory(Path)); }
    ~FTempDirectory() { FPlatformFile::RemoveDirectory(Path,true); }
    std::string File(const char* Name) const { return std::string(*Path)+"/"+Name; }
};
void Edit(FTransactionManager& History,LHistoryNode& Object,int32 Value) {
    FScopedTransaction Scope(History,"Edit value"); ASSERT_TRUE(Object.Modify()); Object.Value=Value;
}
void Tap(FEditorShell& Shell,const std::string& Control) {
    const auto B=Shell.GetControlBounds(Control); ASSERT_GT(B.W,0) << Control;
    FUIEvent E; E.Type=EEventType::PointerDown; E.Position={B.X+B.W/2,B.Y+B.H/2};
    Shell.GetApplication().RouteEvent(E); E.Type=EEventType::PointerUp; Shell.GetApplication().RouteEvent(E);
}
}
TEST(EditorFrameworkTests, ReflectionSnapshotsRestoreScalarsStringsArraysAndTransientValues) {
    FObjectRegistry Registry;
    auto* Object=Registry.NewObject<LHistoryNode>(nullptr,LName("Node"),EObjectFlags::Transactional);
    FTransactionManager History(Registry);
    {
        FScopedTransaction Scope(History,"Composite edit"); ASSERT_TRUE(Object->Modify());
        Object->Value=42; Object->Label="Changed"; Object->Numbers.Add(12);
        ASSERT_TRUE(Object->Modify()); Object->Value=81;
    }
    EXPECT_TRUE(History.IsDirty()); EXPECT_EQ(History.GetHistory().size(),1u);
    ASSERT_TRUE(History.Undo()); EXPECT_EQ(Object->Value,7); EXPECT_EQ(Object->Label,LString("Original")); EXPECT_TRUE(Object->Numbers.IsEmpty());
    EXPECT_FALSE(History.IsDirty()); ASSERT_TRUE(History.Redo()); EXPECT_EQ(Object->Value,81); EXPECT_EQ(Object->Numbers[0],12);
}
TEST(EditorFrameworkTests, NestedTransactionsCoalesceAndCancelRollsBackTheOuterScope) {
    FObjectRegistry Registry; auto* O=Registry.NewObject<LHistoryNode>(nullptr,LName("Node"),EObjectFlags::Transactional);
    FTransactionManager H(Registry);
    {
        FScopedTransaction Outer(H,"Outer"); ASSERT_TRUE(O->Modify()); O->Value=20;
        { FScopedTransaction Inner(H,"Inner"); ASSERT_TRUE(O->Modify()); O->Value=30; }
        EXPECT_FALSE(H.CanUndo());
    }
    EXPECT_EQ(H.GetHistory(),std::vector<std::string>{"Outer"}); ASSERT_TRUE(H.Undo());
    {
        FScopedTransaction Outer(H,"Canceled"); ASSERT_TRUE(O->Modify()); O->Value=99;
        { FScopedTransaction Inner(H,"Cancel inner"); Inner.Cancel(); }
    }
    EXPECT_EQ(O->Value,7); EXPECT_TRUE(H.CanRedo());
}
TEST(EditorFrameworkTests, NoOpKeepsRedoAndNewEditDropsRedoWithCorrectDirtyState) {
    FObjectRegistry R; auto* O=R.NewObject<LHistoryNode>(nullptr,LName("Node"),EObjectFlags::Transactional); FTransactionManager H(R);
    Edit(H,*O,8); H.MarkSaved(); EXPECT_FALSE(H.IsDirty());
    ASSERT_TRUE(H.Undo()); EXPECT_TRUE(H.IsDirty()); Edit(H,*O,7); EXPECT_TRUE(H.CanRedo());
    ASSERT_TRUE(H.Redo()); EXPECT_FALSE(H.IsDirty()); ASSERT_TRUE(H.Undo()); Edit(H,*O,9);
    EXPECT_FALSE(H.CanRedo()); EXPECT_TRUE(H.IsDirty());
}
TEST(EditorFrameworkTests, SnapshotRootsRetainOldReferencesAndReleaseOnHistoryClear) {
    FObjectRegistry R;
    auto* O=R.NewObject<LHistoryNode>(nullptr,LName("Node"),EObjectFlags::Transactional|EObjectFlags::Rooted);
    auto* Target=R.NewObject<LHistoryNode>(nullptr,LName("Target")); O->Reference=Target;
    FTransactionManager H(R);
    { FScopedTransaction S(H,"Clear reference"); ASSERT_TRUE(O->Modify()); O->Reference=nullptr; }
    while (!R.CollectGarbageStep(1)) {}
    EXPECT_EQ(R.FindObject("Target"),Target); EXPECT_FALSE(R.DestroyObject("Target"));
    ASSERT_TRUE(H.Undo()); EXPECT_EQ(O->Reference,Target); ASSERT_TRUE(H.Redo()); H.Clear();
    while (!R.CollectGarbageStep(1)) {}
    EXPECT_EQ(R.FindObject("Target"),nullptr); EXPECT_FALSE(O->HasAnyFlags(EObjectFlags::PendingKill));
}
TEST(EditorFrameworkTests, CountedRootsDoNotChangeFlagsOrReleaseOtherOwners) {
    FObjectRegistry R; auto* O=R.NewObject<LHistoryNode>(nullptr,LName("Node"));
    ASSERT_TRUE(R.RetainObject(*O)); ASSERT_TRUE(R.RetainObject(*O)); R.ReleaseObject(*O);
    while (!R.CollectGarbageStep(100)) {} EXPECT_EQ(R.Num(),1u); EXPECT_EQ(O->GetFlags(),EObjectFlags::None);
    R.ReleaseObject(*O); while (!R.CollectGarbageStep(100)) {} EXPECT_EQ(R.Num(),0u);
}
TEST(EditorFrameworkTests, ClearedRegistryRejectsUndoWithoutDereferencingExpiredObjects) {
    FObjectRegistry R; FTransactionManager H(R); auto* O=R.NewObject<LHistoryNode>(nullptr,LName("Node"),EObjectFlags::Transactional);
    Edit(H,*O,8); R.Clear(); EXPECT_FALSE(H.Undo()); H.Clear();
}
TEST(EditorFrameworkTests, HistoryLimitsEvictOldEntriesAndOversizedCaptureRejectsEdits) {
    FObjectRegistry R; auto* O=R.NewObject<LHistoryNode>(nullptr,LName("Node"),EObjectFlags::Transactional); FTransactionManager H(R,2);
    Edit(H,*O,8); Edit(H,*O,9); Edit(H,*O,10); EXPECT_EQ(H.GetHistory().size(),2u);
    EXPECT_TRUE(H.Undo()); EXPECT_TRUE(H.Undo()); EXPECT_EQ(O->Value,8); EXPECT_FALSE(H.Undo());
    FTransactionManager Tiny(R,1,1); FScopedTransaction S(Tiny,"Too large"); EXPECT_FALSE(O->Modify());
}
TEST(EditorFrameworkTests, PostEditBudgetFailureRollsBackAllRecordedObjects) {
    FObjectRegistry R; auto* O=R.NewObject<LHistoryNode>(nullptr,LName("Node"),EObjectFlags::Transactional); FTransactionManager H(R,2,512);
    auto* Other=R.NewObject<LHistoryNode>(nullptr,LName("Other"),EObjectFlags::Transactional);
    { FScopedTransaction S(H,"Large edit"); ASSERT_TRUE(O->Modify()); ASSERT_TRUE(Other->Modify()); Other->Value=52; O->Label=LString(std::string(1024,'x').c_str()); O->Value=42; }
    EXPECT_EQ(O->Label,LString("Original")); EXPECT_EQ(O->Value,7); EXPECT_FALSE(H.CanUndo());
    EXPECT_EQ(Other->Value,7);
}
TEST(EditorFrameworkTests, ShortcutEditorConflictsAndPersistenceAreTransactional) {
    FUICommandList Commands;
    ASSERT_TRUE(Commands.Register({"Undo","Undo",{EKey::Z,false,true,false},[]{},{},{}}));
    ASSERT_TRUE(Commands.Register({"Save","Save",{EKey::S,false,true,false},[]{},{},{}}));
    EXPECT_FALSE(Commands.Rebind("Save",{EKey::Z,false,true,false}));
    FInputChord Chord; ASSERT_TRUE(ParseChord("Ctrl+Shift+Y",Chord)); EXPECT_EQ(FormatChord(Chord),"Ctrl+Shift+Y");
    EXPECT_FALSE(ParseChord("Ctrl+None",Chord));
    FTempDirectory Dir; ASSERT_TRUE(SaveShortcuts(Dir.File("Keys.ini"),Commands)); Commands.Rebind("Undo",{});
    ASSERT_TRUE(LoadShortcuts(Dir.File("Keys.ini"),Commands)); EXPECT_EQ(Commands.Find("Undo")->Chord.Key,EKey::Z);
    ASSERT_TRUE(FPlatformFile::WriteStringToFile(Dir.File("Keys.ini").c_str(),"[Format]\nVersion=1\n[Shortcuts]\nSave=Ctrl+Z\nUndo=Ctrl+Z\n"));
    EXPECT_FALSE(LoadShortcuts(Dir.File("Keys.ini"),Commands)); EXPECT_EQ(Commands.Find("Save")->Chord.Key,EKey::S);
}
TEST(EditorFrameworkTests, SettingsValidateAndKeepEditorAndProjectScopesSeparate) {
    FEditorShell Shell; FTempDirectory Dir; auto& Settings=Shell.GetSettings();
    EXPECT_FALSE(Settings.Set("UiScale","9")); EXPECT_FALSE(Settings.Set("AutosaveSeconds","nan"));
    ASSERT_TRUE(Settings.Set("UiScale","1.5")); ASSERT_TRUE(Settings.Set("ProjectName","Demo"));
    ASSERT_TRUE(Settings.Save(Dir.File("Prefs.ini"),ESettingScope::Editor)); Settings.Set("UiScale","1"); Settings.Set("ProjectName","Other");
    ASSERT_TRUE(Settings.Load(Dir.File("Prefs.ini"),ESettingScope::Editor)); EXPECT_EQ(Settings.Get("UiScale"),"1.5"); EXPECT_EQ(Settings.Get("ProjectName"),"Other");
    ASSERT_TRUE(FPlatformFile::WriteStringToFile(Dir.File("Prefs.ini").c_str(),"[Format]\nVersion=1\n[Settings]\nUiScale=1.2\nAutosaveSeconds=-1\n"));
    EXPECT_FALSE(Settings.Load(Dir.File("Prefs.ini"),ESettingScope::Editor)); EXPECT_EQ(Settings.Get("UiScale"),"1.5");
}
TEST(EditorFrameworkTests, ConsoleExecutesCompletesAndPreservesDraftHistory) {
    TConsoleVariable<int32> Value("phase11.test",3,"Test command bridge"); FEditorConsole Console;
    ASSERT_TRUE(Console.Execute("phase11.test 42")); EXPECT_EQ(Value.Get(),42);
    EXPECT_FALSE(Console.Execute("phase11.unknown")); EXPECT_EQ(Console.Complete("phase11.t"),std::vector<std::string>{"phase11.test"});
    EXPECT_EQ(Console.Navigate(-1,"draft"),"phase11.unknown"); EXPECT_EQ(Console.Navigate(-1,""),"phase11.test 42");
    Console.Navigate(1,""); EXPECT_EQ(Console.Navigate(1,""),"draft");
    FTempDirectory Dir; ASSERT_TRUE(Console.Save(Dir.File("Console.ini"))); FEditorConsole Restored;
    ASSERT_TRUE(Restored.Load(Dir.File("Console.ini"))); EXPECT_EQ(Restored.GetHistory(),Console.GetHistory());
}
TEST(EditorFrameworkTests, OutputLogCapturesWorkerLinesAndFiltersCategorySeverityAndSearch) {
    auto& Log=FEditorLog::Get(); FLogCategory Category{"Phase11Worker",ELogVerbosity::Verbose};
    std::thread Worker([&] { LOG(Category,Warning,"Needle warning"); LOG(Category,Display,"Other line"); }); Worker.join();
    const auto Lines=Log.Filter("needle","Phase11Worker",ELogVerbosity::Warning);
    ASSERT_EQ(Lines.size(),1u); EXPECT_EQ(Lines[0].Level,ELogVerbosity::Warning);
    for (int I=0; I<1100; ++I) Log.Add("Bounded",ELogVerbosity::Log,"entry");
    EXPECT_EQ(Log.Filter().size(),1000u);
}
TEST(EditorFrameworkTests, AutosaveAndRecoveryRoundTripAndCorruptLoadPreservesDestination) {
    FTempDirectory Dir; FObjectRegistry R; auto* O=R.NewObject<LHistoryNode>(nullptr,LName("Node"),EObjectFlags::Transactional); O->Value=99;
    FEditorRecovery Recovery; Recovery.SetDirectory(*Dir.Path);
    EXPECT_FALSE(Recovery.Tick(4,5,true,R)); EXPECT_TRUE(Recovery.Tick(1,5,true,R)); EXPECT_TRUE(Recovery.HasRecovery());
    FObjectRegistry Loaded; ASSERT_TRUE(Recovery.Restore(Loaded)); EXPECT_EQ(static_cast<LHistoryNode*>(Loaded.FindObject("Node"))->Value,99);
    EXPECT_FALSE(Recovery.Restore(Loaded));
    ASSERT_TRUE(FPlatformFile::WriteStringToFile(Dir.File("Autosave.lasset").c_str(),"corrupt"));
    FObjectRegistry Empty; EXPECT_FALSE(Recovery.Restore(Empty)); EXPECT_EQ(Empty.Num(),0u); EXPECT_TRUE(Recovery.HasRecovery());
    Recovery.Discard(); EXPECT_FALSE(Recovery.HasRecovery());
}
TEST(EditorFrameworkTests, ShellPropertyUndoRedoAndConsoleAreReachableThroughRealUIInput) {
    FEditorShell Shell; FDrawList Draw; Shell.Frame({960,540},.016,Draw); Shell.Frame({960,540},.016,Draw);
    EXPECT_FALSE(Draw.empty()); Tap(Shell,"Increment"); EXPECT_EQ(Shell.GetTestValue(),11); EXPECT_TRUE(Shell.GetTransactions().IsDirty());
    Shell.Frame({960,540},.016,Draw); Tap(Shell,"Undo"); EXPECT_EQ(Shell.GetTestValue(),10);
    Shell.Frame({960,540},.016,Draw); Tap(Shell,"Redo"); EXPECT_EQ(Shell.GetTestValue(),11);
    ASSERT_TRUE(Shell.GetTabs()->OpenTab("OutputLog")); Shell.Frame({960,540},.016,Draw);
    Tap(Shell,"Console"); FUIEvent TextEvent; TextEvent.Type=EEventType::Text; TextEvent.Text="help";
    EXPECT_TRUE(Shell.GetApplication().RouteEvent(TextEvent)); FUIEvent Enter; Enter.Type=EEventType::KeyDown; Enter.Key=EKey::Enter;
    EXPECT_TRUE(Shell.GetApplication().RouteEvent(Enter)); ASSERT_FALSE(Shell.GetConsole().GetHistory().empty()); EXPECT_EQ(Shell.GetConsole().GetHistory().back(),"help");
}
TEST(EditorFrameworkTests, CommandsExtensionsModesAndAssetToolkitWorkWithoutRuntimeEditorDependency) {
    FEditorShell Shell; int Calls=0;
    ASSERT_TRUE(Shell.GetCommands()->Register({"Plugin.Test","Plugin action",{},[&] { ++Calls; },{}, {}}));
    EXPECT_TRUE(Shell.ExtendMenu("Tools","Plugin.Test")); EXPECT_FALSE(Shell.ExtendMenu("Tools","Plugin.Test")); EXPECT_TRUE(Shell.ExtendToolbar("Plugin.Test"));
    EXPECT_TRUE(Shell.GetCommands()->Execute("Plugin.Test")); EXPECT_EQ(Calls,1);
    FEditorModeManager Modes;
    ASSERT_TRUE(Modes.Register({"A","Mode A",[] { return std::make_shared<STextBlock>(); },[&] { ++Calls; },[&] { --Calls; }}));
    ASSERT_TRUE(Modes.Register({"B","Mode B",[] { return std::make_shared<STextBlock>(); },{}, {}}));
    EXPECT_TRUE(Modes.Activate("A")); EXPECT_TRUE(Modes.Activate("A")); EXPECT_EQ(Calls,2); EXPECT_TRUE(Modes.Activate("B")); EXPECT_EQ(Calls,1);
    FAssetEditorToolkit Toolkit("Test asset",std::make_shared<STextBlock>(),std::make_shared<STextBlock>(),[&] { ++Calls; });
    FSlateApplication App; App.SetRoot(Toolkit.GetRoot()); FDrawList Draw; App.Frame({640,360},.016,Draw);
    EXPECT_TRUE(Toolkit.GetCommands()->Execute("Save")); EXPECT_EQ(Calls,2); EXPECT_EQ(Toolkit.GetTabs()->GetDefinitions().size(),2u);
}
TEST(EditorFrameworkTests, ShellPersistsSavedDocumentAndOffersUnsavedRecoveryOnRestart) {
    FTempDirectory Dir;
    { FEditorShell Shell; Shell.SetStoragePath(*Dir.Path); ASSERT_TRUE(Shell.SetTestValue(21)); ASSERT_TRUE(Shell.Save()); EXPECT_FALSE(Shell.GetTransactions().IsDirty()); ASSERT_TRUE(Shell.SetTestValue(34)); ASSERT_TRUE(Shell.GetCommands()->Execute("Autosave")); }
    FEditorShell Restarted; Restarted.SetStoragePath(*Dir.Path); EXPECT_EQ(Restarted.GetTestValue(),21);
    EXPECT_TRUE(Restarted.GetWorkspace()->IsModalOpen()); Restarted.GetWorkspace()->DismissModal(true);
    EXPECT_EQ(Restarted.GetTestValue(),34); EXPECT_TRUE(Restarted.GetTransactions().IsDirty()); EXPECT_TRUE(Restarted.GetTransactions().Undo()); EXPECT_EQ(Restarted.GetTestValue(),21);
}
TEST(EditorFrameworkTests, ShellShortcutsRespectModalIsolationAndLifecycleCancellation) {
    FEditorShell Shell; FDrawList Draw; Shell.Frame({800,360},.016,Draw); ASSERT_TRUE(Shell.SetTestValue(20));
    FUIEvent Undo; Undo.Type=EEventType::KeyDown; Undo.Key=EKey::Z; Undo.bControl=true;
    Shell.GetWorkspace()->ShowModal("Modal",std::make_shared<STextBlock>()); Shell.Frame({800,360},.016,Draw);
    EXPECT_TRUE(Shell.GetApplication().RouteEvent(Undo)); EXPECT_EQ(Shell.GetTestValue(),20);
    Shell.GetWorkspace()->DismissModal(false); Shell.GetApplication().CancelInput(); EXPECT_TRUE(Shell.GetApplication().RouteEvent(Undo)); EXPECT_EQ(Shell.GetTestValue(),10);
    for (int I=0; I<20; ++I) { Shell.GetApplication().CancelInput(); Shell.Frame({I%2 ? 640.0f : 800.0f,320},.016,Draw); }
    EXPECT_FALSE(Draw.empty());
}
TEST(EditorFrameworkTests, NarrowEditorKeepsMenuToolbarOverflowAndSettingsInsideViewport) {
    FEditorShell Shell; FDrawList Draw;
    for (const float Width : {320.0f,480.0f,800.0f}) {
        Shell.Frame({Width,300},.016,Draw); Shell.Frame({Width,300},.016,Draw);
        for (const auto* Id : {"Toolbar.More","Toolbar.Settings"}) {
            const auto B=Shell.GetControlBounds(Id); EXPECT_GT(B.W,0); EXPECT_GE(B.X,0); EXPECT_LE(B.X+B.W,Width);
        }
        if (Width<720) { const auto B=Shell.GetControlBounds("Menu.Compact"); EXPECT_GT(B.W,0); EXPECT_LE(B.X+B.W,Width); }
    }
}
TEST(EditorFrameworkTests, PendingKillRetentionIsReleasedWithoutLeavingAnUndestroyableObject) {
    FObjectRegistry R; auto* O=R.NewObject<LHistoryNode>(nullptr,LName("Node"),EObjectFlags::Transactional); FTransactionManager H(R);
    Edit(H,*O,8); O->SetFlags(EObjectFlags::PendingKill); EXPECT_FALSE(H.Undo()); H.Clear();
    EXPECT_TRUE(R.DestroyObject("Node"));
}
TEST(EditorFrameworkTests, OutputLogPaintsSeverityColorsAfterOpeningAndAfterNewCategoriesArrive) {
    FEditorShell Shell; FDrawList Draw; Shell.GetTabs()->OpenTab("OutputLog"); Shell.Frame({960,540},.016,Draw);
    FEditorLog::Get().Add("NewCategory",ELogVerbosity::Error,"Unique severity marker");
    Shell.Frame({960,540},.016,Draw);
    bool bFound=false;
    for (const auto& E : Draw) if (E.Text.find("Unique severity marker")!=std::string::npos) { bFound=true; EXPECT_NEAR(E.Color.R,.95f,.001f); EXPECT_NEAR(E.Color.G,.25f,.001f); }
    EXPECT_TRUE(bFound);
}
TEST(EditorFrameworkTests, RestartedPropertyInputAndUndoStaySynchronizedWithTheDocument) {
    FTempDirectory Dir;
    { FEditorShell Shell; Shell.SetStoragePath(*Dir.Path); ASSERT_TRUE(Shell.SetTestValue(23)); ASSERT_TRUE(Shell.Save()); }
    FEditorShell Shell; Shell.SetStoragePath(*Dir.Path); FDrawList Draw;
    Shell.Frame({960,540},.016,Draw); Shell.Frame({960,540},.016,Draw); Tap(Shell,"TestProperty");
    ASSERT_TRUE(Shell.GetApplication().GetFocus()); EXPECT_EQ(Shell.GetApplication().GetFocus()->GetEditableText(),"23");
    ASSERT_TRUE(Shell.SetTestValue(56)); Shell.Frame({960,540},.016,Draw); EXPECT_EQ(Shell.GetApplication().GetFocus()->GetEditableText(),"56");
    ASSERT_TRUE(Shell.GetTransactions().Undo()); Shell.Frame({960,540},.016,Draw); EXPECT_EQ(Shell.GetApplication().GetFocus()->GetEditableText(),"23");
}
TEST(EditorFrameworkTests, EmbeddedEditorHasOneDrawerAndNoDockingDemoHeader) {
    FEditorShell Shell; FDrawList Draw; Shell.Frame({960,540},10,Draw);
    EXPECT_EQ(Shell.GetWorkspace()->GetWindowMenuBounds().W,0);
    EXPECT_EQ(Shell.GetWorkspace()->GetTabBounds("ContentDrawer").W,0);
    EXPECT_GT(Shell.GetControlBounds("ContentDrawer").W,0);
    for (const auto& E : Draw) EXPECT_EQ(E.Text.find("Docking layout"),std::string::npos);
    Shell.GetWorkspace()->ShowPanel("ModeToolkit"); Shell.Frame({960,540},.016,Draw);
    const auto Open=Shell.GetWorkspace()->GetContentBounds("ModeToolkit"); EXPECT_GT(Open.W,0);
    Shell.GetWorkspace()->ShowPanel("ModeToolkit"); Shell.Frame({960,540},.016,Draw);
    EXPECT_EQ(Open,Shell.GetWorkspace()->GetContentBounds("ModeToolkit"));
}
TEST(EditorFrameworkTests, ConsoleInputAndRunStayVisibleInAnImeSizedEditorViewport) {
    FEditorShell Shell; FDrawList Draw; Shell.GetTabs()->OpenTab("OutputLog");
    Shell.Frame({800,180},.016,Draw); Shell.Frame({800,180},.016,Draw);
    for (const auto* Id : {"Console","Run"}) {
        const auto B=Shell.GetControlBounds(Id); EXPECT_GT(B.W,0); EXPECT_GT(B.H,0); EXPECT_GE(B.Y,0); EXPECT_LE(B.Y+B.H,180);
    }
}
TEST(EditorFrameworkTests, PhoneHeightDetailsKeepsPropertyAndUndoActionsVisibleAndInteractive) {
    FEditorShell Shell; FDrawList Draw;
    Shell.Frame({760,245},.016,Draw); Shell.Frame({760,245},.016,Draw);
    const auto Content=Shell.GetWorkspace()->GetContentBounds("Details");
    for (const auto* Id : {"TestProperty","Increment","Decrement","Undo","Redo"}) {
        const auto B=Shell.GetControlBounds(Id);
        EXPECT_GT(B.W,0) << Id; EXPECT_GT(B.H,0) << Id;
        EXPECT_GE(B.Y,Content.Y); EXPECT_LE(B.Y+B.H,Content.Y+Content.H+.01f);
    }
    Tap(Shell,"Increment"); EXPECT_EQ(Shell.GetTestValue(),11);
    Shell.Frame({760,245},.016,Draw); Tap(Shell,"Undo"); EXPECT_EQ(Shell.GetTestValue(),10);
    Shell.Frame({760,245},.016,Draw); Tap(Shell,"Redo"); EXPECT_EQ(Shell.GetTestValue(),11);
}
