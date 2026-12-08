#include <gtest/gtest.h>

#include <atomic>
#include <thread>
#include <vector>

#include "Console/ConsoleManager.h"

namespace {

struct FOutputCapture {
    TArray<LString> Lines;
    FConsoleOutput Function() {
        return [this](const LString& Line) { Lines.Add(Line); };
    }
    bool Contains(const char* Text) const {
        for (const LString& Line : Lines) {
            if (Line.Find(Text) != INDEX_NONE) {
                return true;
            }
        }
        return false;
    }
};

}  // namespace

// ---- Variables -------------------------------------------------------------------------------

TEST(ConsoleVariable, IntDefaultAndSet) {
    TConsoleVariable<int32> Var("test.int.basic", 5, "help");
    EXPECT_EQ(Var.Get(), 5);
    EXPECT_EQ(static_cast<int32>(Var), 5);
    EXPECT_TRUE(Var.SetValue(9));
    EXPECT_EQ(Var.GetInt(), 9);
    EXPECT_EQ(Var.GetString(), "9");
    EXPECT_EQ(Var.GetDefaultString(), "5");
}

TEST(ConsoleVariable, FloatDefaultAndSet) {
    TConsoleVariable<float> Var("test.float.basic", 0.5f, "help");
    EXPECT_FLOAT_EQ(Var.Get(), 0.5f);
    EXPECT_TRUE(Var.SetValue(2.25f));
    EXPECT_FLOAT_EQ(Var.GetFloat(), 2.25f);
    EXPECT_EQ(Var.GetString(), "2.25");
    EXPECT_EQ(Var.GetInt(), 2);
}

TEST(ConsoleVariable, BoolDefaultAndSet) {
    TConsoleVariable<bool> Var("test.bool.basic", true, "help");
    EXPECT_TRUE(Var.Get());
    EXPECT_TRUE(Var.SetValue(false));
    EXPECT_FALSE(Var.GetBool());
    EXPECT_EQ(Var.GetString(), "false");
    EXPECT_EQ(Var.GetInt(), 0);
}

TEST(ConsoleVariable, StringDefaultAndSet) {
    TConsoleVariable<LString> Var("test.string.basic", "abc", "help");
    EXPECT_EQ(Var.Get(), "abc");
    EXPECT_TRUE(Var.SetValue("new value"));
    EXPECT_EQ(Var.GetString(), "new value");
}

TEST(ConsoleVariable, SetFromTextParsesByType) {
    TConsoleVariable<int32> Int("test.text.int", 0, "");
    TConsoleVariable<float> Float("test.text.float", 0.0f, "");
    TConsoleVariable<bool> Bool("test.text.bool", false, "");
    EXPECT_TRUE(Int.Set("42"));
    EXPECT_EQ(Int.Get(), 42);
    EXPECT_TRUE(Int.Set("0x10"));
    EXPECT_EQ(Int.Get(), 16);
    EXPECT_TRUE(Float.Set("1.5"));
    EXPECT_FLOAT_EQ(Float.Get(), 1.5f);
    EXPECT_TRUE(Bool.Set("on"));
    EXPECT_TRUE(Bool.Get());
    EXPECT_TRUE(Bool.Set("0"));
    EXPECT_FALSE(Bool.Get());
}

TEST(ConsoleVariable, InvalidTextIsRejectedAndValueKept) {
    TConsoleVariable<int32> Int("test.bad.int", 7, "");
    TConsoleVariable<float> Float("test.bad.float", 1.0f, "");
    TConsoleVariable<bool> Bool("test.bad.bool", true, "");
    EXPECT_FALSE(Int.Set("abc"));
    EXPECT_FALSE(Int.Set("1.5"));
    EXPECT_FALSE(Int.Set("99999999999"));
    EXPECT_FALSE(Float.Set("nan"));
    EXPECT_FALSE(Float.Set("x"));
    EXPECT_FALSE(Bool.Set("maybe"));
    EXPECT_EQ(Int.Get(), 7);
    EXPECT_FLOAT_EQ(Float.Get(), 1.0f);
    EXPECT_TRUE(Bool.Get());
}

TEST(ConsoleVariable, NonFiniteFloatIsRejected) {
    TConsoleVariable<float> Float("test.inf.float", 1.0f, "");
    EXPECT_FALSE(Float.SetFloat(std::numeric_limits<float>::infinity()));
    EXPECT_FALSE(Float.SetFloat(std::numeric_limits<float>::quiet_NaN()));
    EXPECT_FLOAT_EQ(Float.Get(), 1.0f);
}

TEST(ConsoleVariable, TypedSettersOnBase) {
    TConsoleVariable<int32> Int("test.setters.int", 1, "");
    EXPECT_TRUE(Int.SetInt(5));
    EXPECT_EQ(Int.Get(), 5);
    TConsoleVariable<bool> Bool("test.setters.bool", false, "");
    EXPECT_TRUE(Bool.SetBool(true));
    EXPECT_TRUE(Bool.Get());
    TConsoleVariable<float> Float("test.setters.float", 0.0f, "");
    EXPECT_TRUE(Float.SetFloat(3.5f));
    EXPECT_FLOAT_EQ(Float.Get(), 3.5f);
}

TEST(ConsoleVariable, ReadOnlyCannotBeChanged) {
    TConsoleVariable<int32> Var("test.readonly", 3, "", ECVF::ReadOnly);
    EXPECT_FALSE(Var.SetValue(4));
    EXPECT_FALSE(Var.SetValue(4, EConsoleSetBy::Console));
    EXPECT_EQ(Var.Get(), 3);
}

TEST(ConsoleVariable, StrongerSourceBlocksWeakerOne) {
    TConsoleVariable<int32> Var("test.priority", 0, "");
    EXPECT_TRUE(Var.SetValue(1, EConsoleSetBy::ConfigFile));
    EXPECT_TRUE(Var.SetValue(2, EConsoleSetBy::CommandLine));
    EXPECT_FALSE(Var.SetValue(3, EConsoleSetBy::ConfigFile));
    EXPECT_FALSE(Var.SetValue(3, EConsoleSetBy::ProjectSetting));
    EXPECT_EQ(Var.Get(), 2);
    EXPECT_EQ(Var.GetSetBy(), EConsoleSetBy::CommandLine);
    EXPECT_TRUE(Var.SetValue(4, EConsoleSetBy::CommandLine));  // equal strength is fine
    EXPECT_TRUE(Var.SetValue(5, EConsoleSetBy::Console));
    EXPECT_EQ(Var.Get(), 5);
}

TEST(ConsoleVariable, SetByOrderMatchesDocumentation) {
    EXPECT_LT(static_cast<int>(EConsoleSetBy::Constructor), static_cast<int>(EConsoleSetBy::ProjectSetting));
    EXPECT_LT(static_cast<int>(EConsoleSetBy::ProjectSetting), static_cast<int>(EConsoleSetBy::DeviceProfile));
    EXPECT_LT(static_cast<int>(EConsoleSetBy::DeviceProfile), static_cast<int>(EConsoleSetBy::ConfigFile));
    EXPECT_LT(static_cast<int>(EConsoleSetBy::ConfigFile), static_cast<int>(EConsoleSetBy::CommandLine));
    EXPECT_LT(static_cast<int>(EConsoleSetBy::CommandLine), static_cast<int>(EConsoleSetBy::Code));
    EXPECT_LT(static_cast<int>(EConsoleSetBy::Code), static_cast<int>(EConsoleSetBy::Console));
}

TEST(ConsoleVariable, ResetToDefaultForgetsSource) {
    TConsoleVariable<int32> Var("test.reset", 10, "");
    Var.SetValue(20, EConsoleSetBy::Console);
    Var.ResetToDefault();
    EXPECT_EQ(Var.Get(), 10);
    EXPECT_EQ(Var.GetSetBy(), EConsoleSetBy::Constructor);
    EXPECT_TRUE(Var.SetValue(30, EConsoleSetBy::ConfigFile));
}

TEST(ConsoleVariable, ResetToDefaultWorksOnReadOnly) {
    TConsoleVariable<int32> Var("test.reset.readonly", 10, "", ECVF::ReadOnly);
    Var.ResetToDefault();
    EXPECT_EQ(Var.Get(), 10);
}

TEST(ConsoleVariable, OnChangedRunsAfterAcceptedChangeOnly) {
    TConsoleVariable<int32> Var("test.callback", 0, "");
    int Calls = 0;
    int32 SeenValue = -1;
    Var.SetOnChanged([&](FConsoleVariable& Changed) {
        ++Calls;
        SeenValue = Changed.GetInt();
    });
    Var.SetValue(7);
    EXPECT_EQ(Calls, 1);
    EXPECT_EQ(SeenValue, 7);
    Var.Set("garbage");
    EXPECT_EQ(Calls, 1);
    Var.SetValue(8, EConsoleSetBy::Constructor);  // too weak after a Code change
    EXPECT_EQ(Calls, 1);
}

TEST(ConsoleVariable, ConversionsBetweenTypes) {
    TConsoleVariable<float> Float("test.conv.float", 2.9f, "");
    EXPECT_EQ(Float.GetInt(), 2);
    EXPECT_TRUE(Float.GetBool());
    TConsoleVariable<int32> Int("test.conv.int", 0, "");
    EXPECT_FALSE(Int.GetBool());
    EXPECT_FLOAT_EQ(Int.GetFloat(), 0.0f);
    TConsoleVariable<LString> Text("test.conv.string", "12", "");
    EXPECT_EQ(Text.GetInt(), 12);
    EXPECT_FLOAT_EQ(Text.GetFloat(), 12.0f);
    EXPECT_FALSE(Text.GetBool());
    Text.SetValue("true");
    EXPECT_TRUE(Text.GetBool());
    EXPECT_EQ(Text.GetInt(), 0);
}

TEST(ConsoleVariable, FloatPrecisionRoundTrips) {
    TConsoleVariable<float> Var("test.float.precision", 0.0f, "");
    Var.SetValue(0.1f);
    EXPECT_FLOAT_EQ(Var.Get(), 0.1f);
    Var.SetValue(123456.78f);
    EXPECT_FLOAT_EQ(Var.Get(), 123456.78f);
}

TEST(ConsoleVariable, ExposesMetadata) {
    TConsoleVariable<int32> Var("test.meta", 1, "the help text", ECVF::Hidden);
    EXPECT_STREQ(Var.GetName(), "test.meta");
    EXPECT_STREQ(Var.GetHelp(), "the help text");
    EXPECT_EQ(Var.GetType(), EConsoleVariableType::Int);
    EXPECT_EQ(Var.GetFlags(), ECVF::Hidden);
    EXPECT_TRUE(Var.IsRegistered());
}

TEST(ConsoleVariable, ReadsFromManyThreadsWhileWriting) {
    TConsoleVariable<int32> Var("test.threads", 0, "");
    std::atomic<bool> bStop{false};
    std::atomic<int> Bad{0};
    std::vector<std::thread> Readers;
    for (int Index = 0; Index < 3; ++Index) {
        Readers.emplace_back([&] {
            while (!bStop.load()) {
                const int32 Value = Var.Get();
                if (Value < 0 || Value > 1000) {
                    Bad.fetch_add(1);
                }
            }
        });
    }
    for (int32 Value = 0; Value <= 1000; ++Value) {
        Var.SetValue(Value);
    }
    bStop = true;
    for (std::thread& Reader : Readers) {
        Reader.join();
    }
    EXPECT_EQ(Bad.load(), 0);
}

// ---- Registration ----------------------------------------------------------------------------

TEST(ConsoleRegistry, VariablesAreFoundIgnoringCase) {
    TConsoleVariable<int32> Var("Test.Reg.Mixed", 1, "");
    EXPECT_EQ(FConsoleManager::Get().FindVariable("test.reg.mixed"), &Var);
    EXPECT_EQ(FConsoleManager::Get().FindVariable("TEST.REG.MIXED"), &Var);
    EXPECT_TRUE(FConsoleManager::Get().FindVariable("test.reg.other") == nullptr);
}

TEST(ConsoleRegistry, DestructionUnregisters) {
    const int32 Before = FConsoleManager::Get().NumVariables();
    {
        TConsoleVariable<int32> Var("test.reg.scoped", 1, "");
        EXPECT_EQ(FConsoleManager::Get().NumVariables(), Before + 1);
    }
    EXPECT_EQ(FConsoleManager::Get().NumVariables(), Before);
    EXPECT_TRUE(FConsoleManager::Get().FindVariable("test.reg.scoped") == nullptr);
}

TEST(ConsoleRegistry, NameCanBeReusedAfterDestruction) {
    {
        TConsoleVariable<int32> First("test.reg.reuse", 1, "");
    }
    TConsoleVariable<int32> Second("test.reg.reuse", 2, "");
    EXPECT_TRUE(Second.IsRegistered());
    EXPECT_EQ(FConsoleManager::Get().FindVariable("test.reg.reuse"), &Second);
}

TEST(ConsoleRegistry, CommandsAreFoundAndUnregistered) {
    const int32 Before = FConsoleManager::Get().NumCommands();
    {
        FConsoleCommand Command("test.reg.command", "help", [](const TArray<LString>&, const FConsoleOutput&) {});
        EXPECT_EQ(FConsoleManager::Get().FindCommand("TEST.REG.COMMAND"), &Command);
        EXPECT_EQ(FConsoleManager::Get().NumCommands(), Before + 1);
    }
    EXPECT_EQ(FConsoleManager::Get().NumCommands(), Before);
}

// ---- Execute ---------------------------------------------------------------------------------

TEST(ConsoleExecute, NameAloneShowsValue) {
    TConsoleVariable<int32> Var("test.exec.show", 12, "help text");
    FOutputCapture Out;
    EXPECT_TRUE(FConsoleManager::Get().Execute("test.exec.show", Out.Function()));
    ASSERT_EQ(Out.Lines.Num(), 1);
    EXPECT_TRUE(Out.Contains("test.exec.show = 12"));
}

TEST(ConsoleExecute, NameAndValueSets) {
    TConsoleVariable<int32> Var("test.exec.set", 1, "");
    FOutputCapture Out;
    EXPECT_TRUE(FConsoleManager::Get().Execute("test.exec.set 77", Out.Function()));
    EXPECT_EQ(Var.Get(), 77);
    EXPECT_EQ(Var.GetSetBy(), EConsoleSetBy::Console);
    EXPECT_TRUE(Out.Contains("= 77"));
}

TEST(ConsoleExecute, CaseInsensitiveName) {
    TConsoleVariable<int32> Var("test.exec.case", 1, "");
    EXPECT_TRUE(FConsoleManager::Get().Execute("TEST.EXEC.CASE 5"));
    EXPECT_EQ(Var.Get(), 5);
}

TEST(ConsoleExecute, QuestionMarkShowsHelp) {
    TConsoleVariable<int32> Var("test.exec.help", 1, "Frame budget in ms");
    FOutputCapture Out;
    FConsoleManager::Get().Execute("test.exec.help ?", Out.Function());
    EXPECT_TRUE(Out.Contains("Frame budget in ms"));
    EXPECT_EQ(Var.Get(), 1);
}

TEST(ConsoleExecute, BadValueReportsErrorAndKeepsValue) {
    TConsoleVariable<int32> Var("test.exec.bad", 4, "");
    FOutputCapture Out;
    EXPECT_TRUE(FConsoleManager::Get().Execute("test.exec.bad abc", Out.Function()));
    EXPECT_EQ(Var.Get(), 4);
    EXPECT_TRUE(Out.Contains("Cannot set"));
}

TEST(ConsoleExecute, ReadOnlyReportsReadOnly) {
    TConsoleVariable<int32> Var("test.exec.readonly", 4, "", ECVF::ReadOnly);
    FOutputCapture Out;
    EXPECT_TRUE(FConsoleManager::Get().Execute("test.exec.readonly 9", Out.Function()));
    EXPECT_EQ(Var.Get(), 4);
    EXPECT_TRUE(Out.Contains("read-only"));
}

TEST(ConsoleExecute, StringValueMayHaveSeveralWords) {
    TConsoleVariable<LString> Var("test.exec.string", "", "");
    FConsoleManager::Get().Execute("test.exec.string hello big world");
    EXPECT_EQ(Var.Get(), "hello big world");
    FConsoleManager::Get().Execute("test.exec.string \"quoted  value\"");
    EXPECT_EQ(Var.Get(), "quoted  value");
}

TEST(ConsoleExecute, CommandReceivesArguments) {
    TArray<LString> Received;
    FConsoleCommand Command("test.exec.cmd", "", [&](const TArray<LString>& Args, const FConsoleOutput& Output) {
        Received = Args;
        if (Output) {
            Output("done");
        }
    });
    FOutputCapture Out;
    EXPECT_TRUE(FConsoleManager::Get().Execute("test.exec.cmd one \"two words\" 3", Out.Function()));
    ASSERT_EQ(Received.Num(), 3);
    EXPECT_EQ(Received[0], "one");
    EXPECT_EQ(Received[1], "two words");
    EXPECT_EQ(Received[2], "3");
    EXPECT_TRUE(Out.Contains("done"));
}

TEST(ConsoleExecute, CommandWithoutArguments) {
    int Calls = 0;
    FConsoleCommand Command("test.exec.noargs", "", [&](const TArray<LString>& Args, const FConsoleOutput&) {
        EXPECT_EQ(Args.Num(), 0);
        ++Calls;
    });
    EXPECT_TRUE(FConsoleManager::Get().Execute("test.exec.noargs"));
    EXPECT_EQ(Calls, 1);
}

TEST(ConsoleExecute, UnknownCommandReturnsFalse) {
    FOutputCapture Out;
    EXPECT_FALSE(FConsoleManager::Get().Execute("test.exec.nothing", Out.Function()));
    EXPECT_TRUE(Out.Contains("Unknown command"));
}

TEST(ConsoleExecute, EmptyLineReturnsFalse) {
    EXPECT_FALSE(FConsoleManager::Get().Execute(""));
    EXPECT_FALSE(FConsoleManager::Get().Execute("   "));
}

TEST(ConsoleExecute, NullOutputIsAllowed) {
    TConsoleVariable<int32> Var("test.exec.nulloutput", 1, "");
    EXPECT_TRUE(FConsoleManager::Get().Execute("test.exec.nulloutput", nullptr));
    EXPECT_TRUE(FConsoleManager::Get().Execute("test.exec.nulloutput 2", nullptr));
    EXPECT_EQ(Var.Get(), 2);
}

TEST(ConsoleExecute, SourceParameterIsUsed) {
    TConsoleVariable<int32> Var("test.exec.source", 1, "");
    FConsoleManager::Get().Execute("test.exec.source 2", nullptr, EConsoleSetBy::CommandLine);
    EXPECT_EQ(Var.GetSetBy(), EConsoleSetBy::CommandLine);
    FOutputCapture Out;
    FConsoleManager::Get().Execute("test.exec.source 3", Out.Function(), EConsoleSetBy::ConfigFile);
    EXPECT_EQ(Var.Get(), 2);  // blocked by the stronger earlier source
    EXPECT_TRUE(Out.Contains("Cannot set"));
}

TEST(ConsoleExecute, ListShowsMatchingNames) {
    TConsoleVariable<int32> A("test.list.alpha", 1, "");
    TConsoleVariable<int32> B("test.list.beta", 2, "");
    FConsoleCommand C("test.list.cmd", "", [](const TArray<LString>&, const FConsoleOutput&) {});
    FOutputCapture Out;
    EXPECT_TRUE(FConsoleManager::Get().Execute("list test.list.", Out.Function()));
    EXPECT_TRUE(Out.Contains("test.list.alpha = 1"));
    EXPECT_TRUE(Out.Contains("test.list.beta = 2"));
    EXPECT_TRUE(Out.Contains("test.list.cmd (command)"));
    EXPECT_TRUE(Out.Contains("3 names"));
}

TEST(ConsoleExecute, HelpForVariableAndCommand) {
    TConsoleVariable<int32> Var("test.help.var", 1, "variable help");
    FConsoleCommand Command("test.help.cmd", "command help", [](const TArray<LString>&, const FConsoleOutput&) {});
    FOutputCapture Out;
    FConsoleManager::Get().Execute("help test.help.var", Out.Function());
    FConsoleManager::Get().Execute("help test.help.cmd", Out.Function());
    FConsoleManager::Get().Execute("help test.help.none", Out.Function());
    FConsoleManager::Get().Execute("help", Out.Function());
    EXPECT_TRUE(Out.Contains("variable help"));
    EXPECT_TRUE(Out.Contains("command help"));
    EXPECT_TRUE(Out.Contains("No help for"));
    EXPECT_EQ(Out.Lines.Num(), 4);
}

TEST(ConsoleExecute, UserCommandCanOverrideBuiltinName) {
    int Calls = 0;
    FConsoleCommand Command("list", "custom", [&](const TArray<LString>&, const FConsoleOutput&) { ++Calls; });
    EXPECT_TRUE(FConsoleManager::Get().Execute("list"));
    EXPECT_EQ(Calls, 1);
}

// ---- Completion ------------------------------------------------------------------------------

TEST(ConsoleComplete, ReturnsSortedMatchesIgnoringCase) {
    TConsoleVariable<int32> B("test.comp.Beta", 1, "");
    TConsoleVariable<int32> A("test.comp.alpha", 1, "");
    FConsoleCommand C("test.comp.gamma", "", [](const TArray<LString>&, const FConsoleOutput&) {});
    const TArray<LString> Names = FConsoleManager::Get().Complete("TEST.COMP.");
    ASSERT_EQ(Names.Num(), 3);
    EXPECT_EQ(Names[0], "test.comp.alpha");
    EXPECT_EQ(Names[1], "test.comp.Beta");
    EXPECT_EQ(Names[2], "test.comp.gamma");
}

TEST(ConsoleComplete, HiddenNamesAreSkippedUnlessAsked) {
    TConsoleVariable<int32> Visible("test.hidden.visible", 1, "");
    TConsoleVariable<int32> Hidden("test.hidden.secret", 1, "", ECVF::Hidden);
    EXPECT_EQ(FConsoleManager::Get().Complete("test.hidden.").Num(), 1);
    EXPECT_EQ(FConsoleManager::Get().Complete("test.hidden.", true).Num(), 2);
    EXPECT_TRUE(FConsoleManager::Get().Execute("test.hidden.secret"));  // still usable
}

TEST(ConsoleComplete, NoMatchGivesEmptyList) {
    EXPECT_EQ(FConsoleManager::Get().Complete("test.zzz.nothing.").Num(), 0);
}

TEST(ConsoleComplete, EmptyPrefixListsEverythingVisible) {
    TConsoleVariable<int32> Var("test.comp.all", 1, "");
    const TArray<LString> Names = FConsoleManager::Get().Complete("");
    EXPECT_GE(Names.Num(), 1);
    EXPECT_TRUE(Names.Contains(LString("test.comp.all")));
}

// ---- Config section --------------------------------------------------------------------------

TEST(ConsoleConfig, ApplyConfigSectionSetsKnownVariables) {
    TConsoleVariable<int32> Int("test.cfg.int", 1, "");
    TConsoleVariable<bool> Bool("test.cfg.bool", false, "");
    FConfigFile Config;
    Config.ApplyText("[ConsoleVariables]\ntest.cfg.int=9\ntest.cfg.bool=true\ntest.cfg.unknown=1\ntest.cfg.int2=bad\n");
    const int32 Applied = FConsoleManager::Get().ApplyConfigSection(Config, "ConsoleVariables");
    EXPECT_EQ(Applied, 2);
    EXPECT_EQ(Int.Get(), 9);
    EXPECT_TRUE(Bool.Get());
    EXPECT_EQ(Int.GetSetBy(), EConsoleSetBy::ConfigFile);
}

TEST(ConsoleConfig, InvalidValuesAreNotCounted) {
    TConsoleVariable<int32> Int("test.cfg.invalid", 1, "");
    FConfigFile Config;
    Config.ApplyText("[S]\ntest.cfg.invalid=abc\n");
    EXPECT_EQ(FConsoleManager::Get().ApplyConfigSection(Config, "S"), 0);
    EXPECT_EQ(Int.Get(), 1);
}

TEST(ConsoleConfig, ConfigDoesNotOverrideCommandLine) {
    TConsoleVariable<int32> Int("test.cfg.priority", 1, "");
    Int.SetValue(5, EConsoleSetBy::CommandLine);
    FConfigFile Config;
    Config.ApplyText("[S]\ntest.cfg.priority=9\n");
    EXPECT_EQ(FConsoleManager::Get().ApplyConfigSection(Config, "S"), 0);
    EXPECT_EQ(Int.Get(), 5);
}

TEST(ConsoleConfig, MissingSectionAppliesNothing) {
    FConfigFile Config;
    EXPECT_EQ(FConsoleManager::Get().ApplyConfigSection(Config, "Nope"), 0);
}
