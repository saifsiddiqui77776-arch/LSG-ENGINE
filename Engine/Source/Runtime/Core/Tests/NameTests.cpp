#include <gtest/gtest.h>

#include <thread>
#include <vector>

#include "Containers/Map.h"
#include "Containers/Set.h"
#include "Name.h"

TEST(LName, DefaultIsNone) {
    LName N;
    EXPECT_TRUE(N.IsNone());
    EXPECT_EQ(N.GetComparisonIndex(), 0);
    EXPECT_STREQ(N.GetPlainCString(), "None");
}

TEST(LName, EmptyNullAndNoneAreNone) {
    EXPECT_TRUE(LName("").IsNone());
    EXPECT_TRUE(LName(static_cast<const char*>(nullptr)).IsNone());
    EXPECT_TRUE(LName("None").IsNone());
    EXPECT_TRUE(LName("none").IsNone());
    EXPECT_EQ(LName("NONE"), LName());
}

TEST(LName, SameStringSameIndex) {
    LName A("LSG_SameStringTest");
    LName B("LSG_SameStringTest");
    EXPECT_EQ(A, B);
    EXPECT_EQ(A.GetComparisonIndex(), B.GetComparisonIndex());
    EXPECT_FALSE(A.IsNone());
}

TEST(LName, ComparisonIsCaseInsensitive) {
    EXPECT_EQ(LName("LSG_CaseTest"), LName("lsg_casetest"));
    EXPECT_EQ(LName("LSG_CaseTest"), LName("LSG_CASETEST"));
}

TEST(LName, KeepsFirstRegisteredSpelling) {
    LName First("LSG_FirstSpelling");
    LName Second("lsg_firstspelling");
    EXPECT_STREQ(First.GetPlainCString(), "LSG_FirstSpelling");
    EXPECT_STREQ(Second.GetPlainCString(), "LSG_FirstSpelling");
}

TEST(LName, DifferentNamesDiffer) {
    EXPECT_NE(LName("LSG_DiffA"), LName("LSG_DiffB"));
    EXPECT_NE(LName("LSG_DiffA"), LName());
}

TEST(LName, ToStringAndFromLString) {
    LName N(LString("LSG_FromLString"));
    EXPECT_EQ(N.ToString(), LString("LSG_FromLString"));
    EXPECT_EQ(N, LName("LSG_FromLString"));
}

TEST(LName, NumNamesGrowsOnlyForNewNames) {
    const int32 Before = LName::GetNumNames();
    LName A("LSG_GrowthTestUnique");
    EXPECT_EQ(LName::GetNumNames(), Before + 1);
    LName B("lsg_growthtestunique");
    EXPECT_EQ(LName::GetNumNames(), Before + 1);
    EXPECT_EQ(A, B);
}

TEST(LName, PlainCStringStaysValidWhileTableGrows) {
    LName Anchor("LSG_StableAnchor");
    const char* Before = Anchor.GetPlainCString();
    for (int32 I = 0; I < 5000; ++I) {
        LName Filler(LString::Printf("LSG_Filler_%d", I));
        (void)Filler;
    }
    EXPECT_EQ(Anchor.GetPlainCString(), Before);
    EXPECT_STREQ(Before, "LSG_StableAnchor");
}

TEST(LName, HashEqualForEqualNames) {
    EXPECT_EQ(GetTypeHash(LName("LSG_HashTest")), GetTypeHash(LName("lsg_hashtest")));
    EXPECT_NE(GetTypeHash(LName("LSG_HashA")), GetTypeHash(LName("LSG_HashB")));
}

TEST(LName, LexicalLessIgnoresCase) {
    EXPECT_TRUE(LName("LSG_Apple").LexicalLess(LName("lsg_banana")));
    EXPECT_FALSE(LName("LSG_Banana").LexicalLess(LName("lsg_apple")));
    EXPECT_FALSE(LName("LSG_Apple").LexicalLess(LName("lsg_apple")));
}

TEST(LName, WorksAsSetAndMapKey) {
    TSet<LName> Set;
    Set.Add(LName("LSG_KeyA"));
    Set.Add(LName("LSG_KeyB"));
    Set.Add(LName("lsg_keya"));
    EXPECT_EQ(Set.Num(), 2);

    TMap<LName, int32> Map;
    Map.Add(LName("LSG_Health"), 100);
    Map.Add(LName("LSG_Armor"), 50);
    ASSERT_NE(Map.Find(LName("lsg_health")), nullptr);
    EXPECT_EQ(*Map.Find(LName("lsg_health")), 100);
    EXPECT_EQ(Map.Find(LName("LSG_Missing")), nullptr);
}

TEST(LName, ManyDistinctNames) {
    TArray<LName> Names;
    for (int32 I = 0; I < 2000; ++I) {
        Names.Add(LName(LString::Printf("LSG_Many_%d", I)));
    }
    for (int32 I = 0; I < 2000; ++I) {
        EXPECT_EQ(Names[I], LName(LString::Printf("lsg_many_%d", I)));
    }
}

TEST(LName, ThreadsAgreeOnIndices) {
    constexpr int32 NumThreads = 4;
    constexpr int32 NumNamesPerThread = 500;
    std::vector<std::vector<int32>> Results(NumThreads);
    std::vector<std::thread> Threads;
    for (int32 T = 0; T < NumThreads; ++T) {
        Threads.emplace_back([&Results, T]() {
            for (int32 I = 0; I < NumNamesPerThread; ++I) {
                LName N(LString::Printf("LSG_Thread_%d", I));
                Results[static_cast<std::size_t>(T)].push_back(N.GetComparisonIndex());
            }
        });
    }
    for (std::thread& Thread : Threads) {
        Thread.join();
    }
    for (int32 T = 1; T < NumThreads; ++T) {
        EXPECT_EQ(Results[static_cast<std::size_t>(T)], Results[0]);
    }
}
