#include <gtest/gtest.h>

#include "CommandLine.h"

namespace {

FCommandLine ParseText(const char* Text) {
    FCommandLine Line;
    Line.Parse(LString(Text));
    return Line;
}

LString Value(const FCommandLine& Line, const char* Name) {
    LString Out = "<none>";
    Line.GetValue(Name, Out);
    return Out;
}

}  // namespace

TEST(CommandLine, FlagsAndValues) {
    const FCommandLine Line = ParseText("-Windowed -MaxFps=60 -Map=/Game/Start");
    EXPECT_TRUE(Line.HasFlag("Windowed"));
    EXPECT_TRUE(Line.HasFlag("MaxFps"));
    EXPECT_FALSE(Line.HasFlag("Nope"));
    EXPECT_EQ(Value(Line, "MaxFps"), "60");
    EXPECT_EQ(Value(Line, "Map"), "/Game/Start");
    EXPECT_EQ(Line.NumOptions(), 3);
}

TEST(CommandLine, FlagWithoutValueHasNoValue) {
    const FCommandLine Line = ParseText("-Windowed");
    LString Out = "keep";
    EXPECT_TRUE(Line.HasFlag("Windowed"));
    EXPECT_FALSE(Line.GetValue("Windowed", Out));
    EXPECT_EQ(Out, "keep");
}

TEST(CommandLine, NamesIgnoreCase) {
    const FCommandLine Line = ParseText("-MaxFPS=30");
    EXPECT_TRUE(Line.HasFlag("maxfps"));
    EXPECT_EQ(Value(Line, "MAXFPS"), "30");
}

TEST(CommandLine, DoubleDashIsAccepted) {
    const FCommandLine Line = ParseText("--verbose --level=3");
    EXPECT_TRUE(Line.HasFlag("verbose"));
    EXPECT_EQ(Value(Line, "level"), "3");
}

TEST(CommandLine, LastDuplicateWins) {
    const FCommandLine Line = ParseText("-Fps=30 -Fps=60");
    EXPECT_EQ(Value(Line, "Fps"), "60");
    EXPECT_EQ(Line.NumOptions(), 2);
}

TEST(CommandLine, PositionalArguments) {
    const FCommandLine Line = ParseText("map.lmap other -Flag third");
    ASSERT_EQ(Line.GetPositional().Num(), 3);
    EXPECT_EQ(Line.GetPositional()[0], "map.lmap");
    EXPECT_EQ(Line.GetPositional()[1], "other");
    EXPECT_EQ(Line.GetPositional()[2], "third");
}

TEST(CommandLine, NegativeNumberIsPositional) {
    const FCommandLine Line = ParseText("-5 -1.5");
    EXPECT_EQ(Line.NumOptions(), 0);
    EXPECT_EQ(Line.GetPositional().Num(), 2);
}

TEST(CommandLine, LoneDashAndEqualsAreNotOptions) {
    const FCommandLine Line = ParseText("- -- -=x");
    EXPECT_EQ(Line.NumOptions(), 0);
    EXPECT_EQ(Line.GetPositional().Num(), 3);
}

TEST(CommandLine, QuotedValueKeepsSpaces) {
    const FCommandLine Line = ParseText("-Title=\"My Great Game\" -Other=1");
    EXPECT_EQ(Value(Line, "Title"), "My Great Game");
    EXPECT_EQ(Value(Line, "Other"), "1");
}

TEST(CommandLine, EmptyValue) {
    const FCommandLine Line = ParseText("-Name=");
    LString Out = "keep";
    EXPECT_TRUE(Line.GetValue("Name", Out));
    EXPECT_EQ(Out, "");
}

TEST(CommandLine, ValueMayContainEquals) {
    const FCommandLine Line = ParseText("-CVars=a=1,b=2");
    EXPECT_EQ(Value(Line, "CVars"), "a=1,b=2");
}

TEST(CommandLine, EmptyInput) {
    const FCommandLine Line = ParseText("");
    EXPECT_EQ(Line.NumOptions(), 0);
    EXPECT_EQ(Line.GetPositional().Num(), 0);
}

TEST(CommandLine, ParseFromArgvSkipsProgramName) {
    const char* Argv[] = {"engine", "-Windowed", "-Fps=45", "start.lmap"};
    FCommandLine Line;
    Line.Parse(4, Argv);
    EXPECT_TRUE(Line.HasFlag("Windowed"));
    EXPECT_EQ(Value(Line, "Fps"), "45");
    ASSERT_EQ(Line.GetPositional().Num(), 1);
    EXPECT_EQ(Line.GetPositional()[0], "start.lmap");
}

TEST(CommandLine, ParseFromArgvWithOnlyProgramName) {
    const char* Argv[] = {"engine"};
    FCommandLine Line;
    Line.Parse(1, Argv);
    EXPECT_EQ(Line.NumOptions(), 0);
    Line.Parse(0, nullptr);
    EXPECT_EQ(Line.NumOptions(), 0);
}

TEST(CommandLine, ArgvValuesKeepSpacesWithoutQuotes) {
    const char* Argv[] = {"engine", "-Title=My Game"};
    FCommandLine Line;
    Line.Parse(2, Argv);
    EXPECT_EQ(Value(Line, "Title"), "My Game");
}

TEST(CommandLine, ParseFromArrayOfArguments) {
    TArray<LString> Args;
    Args.Add("-A=1");
    Args.Add("pos");
    FCommandLine Line;
    Line.Parse(Args);
    EXPECT_EQ(Value(Line, "A"), "1");
    EXPECT_EQ(Line.GetPositional().Num(), 1);
}

TEST(CommandLine, ParseReplacesEarlierContent) {
    FCommandLine Line;
    Line.Parse(LString("-Old=1 oldpos"));
    Line.Parse(LString("-New=2"));
    EXPECT_FALSE(Line.HasFlag("Old"));
    EXPECT_TRUE(Line.HasFlag("New"));
    EXPECT_EQ(Line.GetPositional().Num(), 0);
}

TEST(CommandLine, ResetClears) {
    FCommandLine Line = ParseText("-A=1 x");
    Line.Reset();
    EXPECT_EQ(Line.NumOptions(), 0);
    EXPECT_EQ(Line.GetPositional().Num(), 0);
}

TEST(CommandLine, TypedGetters) {
    const FCommandLine Line = ParseText("-Count=12 -Scale=1.5 -Debug -Fast=no -Bad=xyz -Slow=on");
    int32 Int = 0;
    float Float = 0.0f;
    bool Bool = false;
    EXPECT_TRUE(Line.GetInt("Count", Int));
    EXPECT_EQ(Int, 12);
    EXPECT_TRUE(Line.GetFloat("Scale", Float));
    EXPECT_FLOAT_EQ(Float, 1.5f);
    EXPECT_TRUE(Line.GetBool("Debug", Bool));
    EXPECT_TRUE(Bool);
    EXPECT_TRUE(Line.GetBool("Fast", Bool));
    EXPECT_FALSE(Bool);
    EXPECT_TRUE(Line.GetBool("Slow", Bool));
    EXPECT_TRUE(Bool);
}

TEST(CommandLine, TypedGettersFailOnInvalidOrMissing) {
    const FCommandLine Line = ParseText("-Bad=xyz -Flag");
    int32 Int = 7;
    float Float = 7.0f;
    bool Bool = true;
    EXPECT_FALSE(Line.GetInt("Bad", Int));
    EXPECT_FALSE(Line.GetFloat("Bad", Float));
    EXPECT_FALSE(Line.GetBool("Bad", Bool));
    EXPECT_FALSE(Line.GetInt("Missing", Int));
    EXPECT_FALSE(Line.GetInt("Flag", Int));  // no value
    EXPECT_FALSE(Line.GetBool("Missing", Bool));
    EXPECT_EQ(Int, 7);
    EXPECT_FLOAT_EQ(Float, 7.0f);
    EXPECT_TRUE(Bool);
}

TEST(CommandLine, GlobalInstanceIsShared) {
    EXPECT_EQ(&FCommandLine::Get(), &FCommandLine::Get());
}

// ---- ApplyToConsole --------------------------------------------------------------------------

TEST(CommandLineConsole, CVarsOptionSetsVariables) {
    TConsoleVariable<int32> Int("test.cl.int", 1, "");
    TConsoleVariable<bool> Bool("test.cl.bool", false, "");
    const FCommandLine Line = ParseText("-CVars=test.cl.int=5,test.cl.bool=true");
    const int32 Applied = Line.ApplyToConsole(FConsoleManager::Get());
    EXPECT_EQ(Applied, 2);
    EXPECT_EQ(Int.Get(), 5);
    EXPECT_TRUE(Bool.Get());
    EXPECT_EQ(Int.GetSetBy(), EConsoleSetBy::CommandLine);
}

TEST(CommandLineConsole, CVarsTrimsSpacesAndSkipsUnknown) {
    TConsoleVariable<int32> Int("test.cl.trim", 1, "");
    const FCommandLine Line = ParseText("\"-CVars= test.cl.trim = 8 , test.cl.unknown=1,noequals\"");
    TArray<LString> Messages;
    const int32 Applied =
        Line.ApplyToConsole(FConsoleManager::Get(), [&](const LString& Text) { Messages.Add(Text); });
    EXPECT_EQ(Applied, 1);
    EXPECT_EQ(Int.Get(), 8);
    EXPECT_EQ(Messages.Num(), 1);  // only the unknown variable is reported
}

TEST(CommandLineConsole, ExecCmdsRunsLinesInOrder) {
    TArray<LString> Calls;
    FConsoleCommand First("test.cl.first", "", [&](const TArray<LString>& Args, const FConsoleOutput&) {
        Calls.Add("first " + (Args.Num() > 0 ? Args[0] : LString()));
    });
    FConsoleCommand Second("test.cl.second", "", [&](const TArray<LString>&, const FConsoleOutput&) { Calls.Add("second"); });
    const FCommandLine Line = ParseText("-ExecCmds=\"test.cl.first a; test.cl.second;  ;test.cl.first b\"");
    EXPECT_EQ(Line.ApplyToConsole(FConsoleManager::Get()), 3);
    ASSERT_EQ(Calls.Num(), 3);
    EXPECT_EQ(Calls[0], "first a");
    EXPECT_EQ(Calls[1], "second");
    EXPECT_EQ(Calls[2], "first b");
}

TEST(CommandLineConsole, ExecCmdsCanSetVariablesWithCommandLineSource) {
    TConsoleVariable<int32> Var("test.cl.exec.var", 1, "");
    const FCommandLine Line = ParseText("-ExecCmds=\"test.cl.exec.var 42\"");
    EXPECT_EQ(Line.ApplyToConsole(FConsoleManager::Get()), 1);
    EXPECT_EQ(Var.Get(), 42);
    EXPECT_EQ(Var.GetSetBy(), EConsoleSetBy::CommandLine);
}

TEST(CommandLineConsole, UnknownExecCommandsAreNotCounted) {
    const FCommandLine Line = ParseText("-ExecCmds=\"test.cl.does.not.exist 1\"");
    EXPECT_EQ(Line.ApplyToConsole(FConsoleManager::Get()), 0);
}

TEST(CommandLineConsole, NothingToApply) {
    const FCommandLine Line = ParseText("-Windowed map");
    EXPECT_EQ(Line.ApplyToConsole(FConsoleManager::Get()), 0);
}

TEST(CommandLineConsole, CommandLineBeatsConfigFile) {
    TConsoleVariable<int32> Var("test.cl.priority", 1, "");
    const FCommandLine Line = ParseText("-CVars=test.cl.priority=3");
    Line.ApplyToConsole(FConsoleManager::Get());
    FConfigFile Config;
    Config.ApplyText("[ConsoleVariables]\ntest.cl.priority=99\n");
    FConsoleManager::Get().ApplyConfigSection(Config, "ConsoleVariables");
    EXPECT_EQ(Var.Get(), 3);
}
