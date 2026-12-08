#include <gtest/gtest.h>

#include "Config/ConfigFile.h"

namespace {

FConfigFile Parse(const char* Text, int32* OutSkipped = nullptr) {
    FConfigFile File;
    const int32 Skipped = File.ApplyText(Text);
    if (OutSkipped != nullptr) {
        *OutSkipped = Skipped;
    }
    return File;
}

LString Get(const FConfigFile& File, const char* Section, const char* Key) {
    LString Value = "<missing>";
    File.GetString(Section, Key, Value);
    return Value;
}

}  // namespace

TEST(ConfigFile, ParsesSectionsAndKeys) {
    const FConfigFile File = Parse("[Engine]\nMaxFps=60\nName=Hero\n[Game]\nLevel=3\n");
    EXPECT_EQ(File.NumSections(), 2);
    EXPECT_EQ(Get(File, "Engine", "MaxFps"), "60");
    EXPECT_EQ(Get(File, "Engine", "Name"), "Hero");
    EXPECT_EQ(Get(File, "Game", "Level"), "3");
}

TEST(ConfigFile, EmptyTextGivesEmptyFile) {
    const FConfigFile File = Parse("");
    EXPECT_EQ(File.NumSections(), 0);
}

TEST(ConfigFile, SectionAndKeyNamesIgnoreCase) {
    const FConfigFile File = Parse("[Engine]\nMaxFPS=30\n");
    EXPECT_EQ(Get(File, "engine", "maxfps"), "30");
    EXPECT_EQ(Get(File, "ENGINE", "MAXFPS"), "30");
    EXPECT_TRUE(File.HasSection("eNgInE"));
    EXPECT_TRUE(File.HasKey("engine", "MaxFps"));
}

TEST(ConfigFile, SameSectionTwiceIsMerged) {
    const FConfigFile File = Parse("[A]\nx=1\n[B]\ny=2\n[a]\nz=3\n");
    EXPECT_EQ(File.NumSections(), 2);
    EXPECT_EQ(Get(File, "A", "x"), "1");
    EXPECT_EQ(Get(File, "A", "z"), "3");
}

TEST(ConfigFile, CommentsAndBlankLinesAreIgnored) {
    int32 Skipped = -1;
    const FConfigFile File = Parse("; comment\n# another\n\n[S]\n  ; indented comment\nk=v\n", &Skipped);
    EXPECT_EQ(Skipped, 0);
    EXPECT_EQ(Get(File, "S", "k"), "v");
    EXPECT_EQ(File.GetKeys("S").Num(), 1);
}

TEST(ConfigFile, TrimsSpacesAroundNamesAndValues) {
    const FConfigFile File = Parse("[ Spaced ]\n  Key  =   some value   \n");
    EXPECT_EQ(Get(File, "Spaced", "Key"), "some value");
}

TEST(ConfigFile, HandlesWindowsLineEndings) {
    const FConfigFile File = Parse("[S]\r\nk=v\r\nn=1\r\n");
    EXPECT_EQ(Get(File, "S", "k"), "v");
    EXPECT_EQ(Get(File, "S", "n"), "1");
}

TEST(ConfigFile, SkipsUtf8ByteOrderMark) {
    const FConfigFile File = Parse("\xEF\xBB\xBF[S]\nk=v\n");
    EXPECT_EQ(Get(File, "S", "k"), "v");
}

TEST(ConfigFile, ValueMayContainEqualsSemicolonAndHash) {
    const FConfigFile File = Parse("[S]\nurl=a=b;c#d\n");
    EXPECT_EQ(Get(File, "S", "url"), "a=b;c#d");
}

TEST(ConfigFile, QuotesAreRemovedAndKeepInnerSpaces) {
    const FConfigFile File = Parse("[S]\nname=\"  padded  \"\nempty=\"\"\n");
    EXPECT_EQ(Get(File, "S", "name"), "  padded  ");
    EXPECT_EQ(Get(File, "S", "empty"), "");
    EXPECT_TRUE(File.HasKey("S", "empty"));
}

TEST(ConfigFile, EmptyValueIsStored) {
    const FConfigFile File = Parse("[S]\nk=\n");
    EXPECT_TRUE(File.HasKey("S", "k"));
    EXPECT_EQ(Get(File, "S", "k"), "");
}

TEST(ConfigFile, MalformedLinesAreSkippedAndCounted) {
    int32 Skipped = 0;
    const FConfigFile File = Parse("before=section\n[S]\nno equals sign\n=novalue_key\nok=1\n[Broken\nafter=broken\n[]\nx=y\n", &Skipped);
    // "before=section" (no section), "no equals sign", "=novalue_key", "[Broken", "after=broken" (section
    // closed by the broken header), "[]", "x=y" (no section after the empty header)
    EXPECT_EQ(Skipped, 7);
    EXPECT_EQ(Get(File, "S", "ok"), "1");
    EXPECT_EQ(File.NumSections(), 1);
}

TEST(ConfigFile, PlainKeyReplacesPreviousValue) {
    const FConfigFile File = Parse("[S]\nk=1\nk=2\n");
    EXPECT_EQ(Get(File, "S", "k"), "2");
    EXPECT_EQ(File.GetArray("S", "k").Num(), 1);
}

TEST(ConfigFile, PlusAddsUniqueValues) {
    const FConfigFile File = Parse("[S]\n+List=a\n+List=b\n+List=a\n");
    const TArray<LString> List = File.GetArray("S", "List");
    ASSERT_EQ(List.Num(), 2);
    EXPECT_EQ(List[0], "a");
    EXPECT_EQ(List[1], "b");
}

TEST(ConfigFile, DotAddsEvenDuplicates) {
    const FConfigFile File = Parse("[S]\n.List=a\n.List=a\n");
    EXPECT_EQ(File.GetArray("S", "List").Num(), 2);
}

TEST(ConfigFile, MinusRemovesMatchingValue) {
    const FConfigFile File = Parse("[S]\n+List=a\n+List=b\n+List=c\n-List=b\n");
    const TArray<LString> List = File.GetArray("S", "List");
    ASSERT_EQ(List.Num(), 2);
    EXPECT_EQ(List[0], "a");
    EXPECT_EQ(List[1], "c");
}

TEST(ConfigFile, MinusOfLastValueRemovesKey) {
    const FConfigFile File = Parse("[S]\n+List=a\n-List=a\n");
    EXPECT_FALSE(File.HasKey("S", "List"));
}

TEST(ConfigFile, MinusOfMissingValueOrKeyIsHarmless) {
    int32 Skipped = 0;
    const FConfigFile File = Parse("[S]\n+List=a\n-List=zzz\n-Nokey=x\n", &Skipped);
    EXPECT_EQ(Skipped, 0);
    EXPECT_EQ(File.GetArray("S", "List").Num(), 1);
}

TEST(ConfigFile, BangRemovesKey) {
    const FConfigFile File = Parse("[S]\n+List=a\n+List=b\nOther=1\n!List=\n");
    EXPECT_FALSE(File.HasKey("S", "List"));
    EXPECT_TRUE(File.HasKey("S", "Other"));
}

TEST(ConfigFile, PlainKeyAfterArrayCollapsesToSingleValue) {
    const FConfigFile File = Parse("[S]\n+List=a\n+List=b\nList=z\n");
    const TArray<LString> List = File.GetArray("S", "List");
    ASSERT_EQ(List.Num(), 1);
    EXPECT_EQ(List[0], "z");
}

TEST(ConfigFile, GetStringReturnsLastArrayValue) {
    const FConfigFile File = Parse("[S]\n+List=a\n+List=b\n");
    EXPECT_EQ(Get(File, "S", "List"), "b");
}

TEST(ConfigFile, LayeredApplyOverridesAndExtends) {
    FConfigFile File;
    File.ApplyText("[Rendering]\nQuality=High\nShadows=true\n+Ext=a\n");
    File.ApplyText("[Rendering]\nQuality=Low\n+Ext=b\n[New]\nk=1\n");
    EXPECT_EQ(Get(File, "Rendering", "Quality"), "Low");
    EXPECT_EQ(Get(File, "Rendering", "Shadows"), "true");
    EXPECT_EQ(File.GetArray("Rendering", "Ext").Num(), 2);
    EXPECT_EQ(Get(File, "New", "k"), "1");
}

TEST(ConfigFile, TypedGetters) {
    const FConfigFile File = Parse("[T]\nI=42\nNeg=-7\nF=2.5\nB=yes\nBig=5000000000\nHex=0x20\nText=hello\n");
    int32 Int = 0;
    int64 Wide = 0;
    float Float = 0.0f;
    double Double = 0.0;
    bool Bool = false;
    EXPECT_TRUE(File.GetInt("T", "I", Int));
    EXPECT_EQ(Int, 42);
    EXPECT_TRUE(File.GetInt("T", "Neg", Int));
    EXPECT_EQ(Int, -7);
    EXPECT_TRUE(File.GetInt("T", "Hex", Int));
    EXPECT_EQ(Int, 32);
    EXPECT_TRUE(File.GetInt64("T", "Big", Wide));
    EXPECT_EQ(Wide, 5000000000LL);
    EXPECT_TRUE(File.GetFloat("T", "F", Float));
    EXPECT_FLOAT_EQ(Float, 2.5f);
    EXPECT_TRUE(File.GetDouble("T", "F", Double));
    EXPECT_DOUBLE_EQ(Double, 2.5);
    EXPECT_TRUE(File.GetBool("T", "B", Bool));
    EXPECT_TRUE(Bool);
}

TEST(ConfigFile, TypedGettersFailOnBadTextAndKeepOutput) {
    const FConfigFile File = Parse("[T]\nText=hello\nBig=5000000000\n");
    int32 Int = 99;
    float Float = 9.0f;
    bool Bool = true;
    EXPECT_FALSE(File.GetInt("T", "Text", Int));
    EXPECT_FALSE(File.GetInt("T", "Big", Int));  // does not fit in 32 bits
    EXPECT_FALSE(File.GetFloat("T", "Text", Float));
    EXPECT_FALSE(File.GetBool("T", "Text", Bool));
    EXPECT_FALSE(File.GetInt("T", "Missing", Int));
    EXPECT_FALSE(File.GetInt("Nope", "Text", Int));
    EXPECT_EQ(Int, 99);
    EXPECT_FLOAT_EQ(Float, 9.0f);
    EXPECT_TRUE(Bool);
}

TEST(ConfigFile, MissingLookupsReturnFalseOrEmpty) {
    const FConfigFile File = Parse("[S]\nk=v\n");
    LString Value = "keep";
    EXPECT_FALSE(File.GetString("S", "nope", Value));
    EXPECT_FALSE(File.GetString("Nope", "k", Value));
    EXPECT_EQ(Value, "keep");
    EXPECT_EQ(File.GetArray("S", "nope").Num(), 0);
    EXPECT_EQ(File.GetKeys("Nope").Num(), 0);
    EXPECT_FALSE(File.HasSection("Nope"));
    EXPECT_FALSE(File.HasKey("S", "nope"));
}

TEST(ConfigFile, GetKeysAndSectionNamesKeepFirstSeenOrder) {
    const FConfigFile File = Parse("[Zed]\nb=1\na=2\n[Alpha]\nc=3\n");
    const TArray<LString> Sections = File.GetSectionNames();
    ASSERT_EQ(Sections.Num(), 2);
    EXPECT_EQ(Sections[0], "Zed");
    EXPECT_EQ(Sections[1], "Alpha");
    const TArray<LString> Keys = File.GetKeys("Zed");
    ASSERT_EQ(Keys.Num(), 2);
    EXPECT_EQ(Keys[0], "b");
    EXPECT_EQ(Keys[1], "a");
}

TEST(ConfigFile, SetStringCreatesAndReplaces) {
    FConfigFile File;
    File.SetString("New", "k", "1");
    EXPECT_EQ(Get(File, "New", "k"), "1");
    File.AddToArray("New", "k", "2");
    EXPECT_EQ(File.GetArray("New", "k").Num(), 2);
    File.SetString("new", "K", "3");
    EXPECT_EQ(File.GetArray("New", "k").Num(), 1);
    EXPECT_EQ(Get(File, "New", "k"), "3");
    EXPECT_EQ(File.NumSections(), 1);
}

TEST(ConfigFile, RemoveKey) {
    FConfigFile File;
    File.SetString("S", "a", "1");
    File.SetString("S", "b", "2");
    EXPECT_TRUE(File.RemoveKey("S", "a"));
    EXPECT_FALSE(File.RemoveKey("S", "a"));
    EXPECT_FALSE(File.RemoveKey("Nope", "a"));
    EXPECT_FALSE(File.HasKey("S", "a"));
    EXPECT_TRUE(File.HasKey("S", "b"));
}

TEST(ConfigFile, ClearRemovesEverything) {
    FConfigFile File = Parse("[S]\nk=v\n");
    File.Clear();
    EXPECT_EQ(File.NumSections(), 0);
    EXPECT_FALSE(File.HasKey("S", "k"));
}

TEST(ConfigFile, ToTextRoundTrips) {
    FConfigFile Original;
    Original.SetString("Engine", "MaxFps", "60");
    Original.SetString("Engine", "Name", "  spaced  ");
    Original.SetString("Engine", "Empty", "");
    Original.AddToArray("Paths", "Dir", "/a");
    Original.AddToArray("Paths", "Dir", "/b");
    Original.AddToArray("Paths", "Dir", "/a");  // duplicate must survive
    Original.SetString("Other", "Quote", "\"q\"");
    FConfigFile Loaded;
    EXPECT_EQ(Loaded.ApplyText(Original.ToText()), 0);
    EXPECT_EQ(Get(Loaded, "Engine", "MaxFps"), "60");
    EXPECT_EQ(Get(Loaded, "Engine", "Name"), "  spaced  ");
    EXPECT_EQ(Get(Loaded, "Engine", "Empty"), "");
    const TArray<LString> Dirs = Loaded.GetArray("Paths", "Dir");
    ASSERT_EQ(Dirs.Num(), 3);
    EXPECT_EQ(Dirs[2], "/a");
    EXPECT_EQ(Get(Loaded, "Other", "Quote"), "\"q\"");
    EXPECT_EQ(Loaded.ToText(), Original.ToText());
}

TEST(ConfigFile, ToTextOfEmptyFileIsEmpty) {
    FConfigFile File;
    EXPECT_TRUE(File.ToText().IsEmpty());
}

TEST(ConfigFile, ManyKeysStayCorrect) {
    FConfigFile File;
    for (int32 Index = 0; Index < 500; ++Index) {
        File.SetString("Big", LString("Key") + LString::FromInt(Index), LString::FromInt(Index * 2));
    }
    EXPECT_EQ(File.GetKeys("Big").Num(), 500);
    int32 Value = 0;
    ASSERT_TRUE(File.GetInt("Big", "Key321", Value));
    EXPECT_EQ(Value, 642);
}

// ---- FConfigCache ----------------------------------------------------------------------------

TEST(ConfigCache, FindOrAddAndFindIgnoreCase) {
    FConfigCache Cache;
    EXPECT_TRUE(Cache.Find("Engine") == nullptr);
    FConfigFile& File = Cache.FindOrAdd("Engine");
    File.SetString("S", "k", "v");
    EXPECT_EQ(Cache.Find("engine"), &File);
    EXPECT_EQ(&Cache.FindOrAdd("ENGINE"), &File);
    EXPECT_EQ(Cache.NumFiles(), 1);
    EXPECT_TRUE(Cache.Remove("Engine"));
    EXPECT_FALSE(Cache.Remove("Engine"));
    EXPECT_EQ(Cache.NumFiles(), 0);
}

TEST(ConfigCache, LoadLayersMergesInOrderAndSkipsMissing) {
    FVirtualFileSystem Vfs;
    auto Memory = MakeShared<FMemoryMountProvider>();
    Memory->AddTextFile("/Engine/Config/BaseEngine.ini", "[R]\nQuality=High\n+Ext=a\n");
    Memory->AddTextFile("/Saved/Config/Engine.ini", "[R]\nQuality=Low\n+Ext=b\n");
    Vfs.Mount("/", Memory);
    FConfigCache Cache;
    const int32 Applied = Cache.LoadStandardLayers("Engine", Vfs);
    EXPECT_EQ(Applied, 2);  // /Game/Config/DefaultEngine.ini does not exist
    FConfigFile* File = Cache.Find("Engine");
    ASSERT_TRUE(File != nullptr);
    LString Quality;
    EXPECT_TRUE(File->GetString("R", "Quality", Quality));
    EXPECT_EQ(Quality, "Low");
    EXPECT_EQ(File->GetArray("R", "Ext").Num(), 2);
}

TEST(ConfigCache, LoadLayersReplacesPreviousContent) {
    FVirtualFileSystem Vfs;
    auto Memory = MakeShared<FMemoryMountProvider>();
    Memory->AddTextFile("/a.ini", "[S]\nnew=1\n");
    Vfs.Mount("/", Memory);
    FConfigCache Cache;
    Cache.FindOrAdd("X").SetString("S", "old", "1");
    TArray<LString> Layers;
    Layers.Add("/a.ini");
    EXPECT_EQ(Cache.LoadLayers("X", Layers, Vfs), 1);
    EXPECT_FALSE(Cache.Find("X")->HasKey("S", "old"));
    EXPECT_TRUE(Cache.Find("X")->HasKey("S", "new"));
}

TEST(ConfigCache, LoadLayersWithNoFilesGivesEmptyFile) {
    FVirtualFileSystem Vfs;
    FConfigCache Cache;
    EXPECT_EQ(Cache.LoadStandardLayers("Game", Vfs), 0);
    ASSERT_TRUE(Cache.Find("Game") != nullptr);
    EXPECT_EQ(Cache.Find("Game")->NumSections(), 0);
}

TEST(ConfigCache, SaveWritesThroughVfsAndCanBeLoadedAgain) {
    FVirtualFileSystem Vfs;
    auto Memory = MakeShared<FMemoryMountProvider>();
    Vfs.Mount("/Saved", Memory);
    FConfigCache Cache;
    Cache.FindOrAdd("Input").SetString("Keys", "Jump", "Space");
    EXPECT_TRUE(Cache.Save("Input", "/Saved/Config/Input.ini", Vfs));
    EXPECT_TRUE(Memory->Exists("/Config/Input.ini"));
    EXPECT_FALSE(Cache.Save("Missing", "/Saved/Config/Missing.ini", Vfs));
    FConfigCache Other;
    TArray<LString> Layers;
    Layers.Add("/Saved/Config/Input.ini");
    EXPECT_EQ(Other.LoadLayers("Input", Layers, Vfs), 1);
    LString Jump;
    EXPECT_TRUE(Other.Find("Input")->GetString("Keys", "Jump", Jump));
    EXPECT_EQ(Jump, "Space");
}

TEST(ConfigCache, SaveToReadOnlyLocationFails) {
    FVirtualFileSystem Vfs;
    FConfigCache Cache;
    Cache.FindOrAdd("A").SetString("S", "k", "v");
    EXPECT_FALSE(Cache.Save("A", "/Nowhere/a.ini", Vfs));
}

TEST(ConfigCache, GlobalInstanceIsShared) {
    EXPECT_EQ(&FConfigCache::Get(), &FConfigCache::Get());
}
