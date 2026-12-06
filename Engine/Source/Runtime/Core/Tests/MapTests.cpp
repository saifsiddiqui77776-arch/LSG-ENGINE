#include <gtest/gtest.h>

#include <map>
#include <string>
#include <utility>

#include "Containers/Array.h"
#include "Containers/Map.h"

namespace {

struct FStringKey {
    explicit FStringKey(std::string InText) : Text(std::move(InText)) {}
    bool operator==(const FStringKey& Other) const { return Text == Other.Text; }
    std::string Text;
};
inline uint32 GetTypeHash(const FStringKey& Key) {
    return HashCString(Key.Text.c_str());
}

struct FTrackedValue {
    static int Alive;
    explicit FTrackedValue(int32 InValue = 0) : Value(InValue) { ++Alive; }
    FTrackedValue(const FTrackedValue& Other) : Value(Other.Value) { ++Alive; }
    FTrackedValue(FTrackedValue&& Other) noexcept : Value(Other.Value) { ++Alive; }
    FTrackedValue& operator=(const FTrackedValue&) = default;
    FTrackedValue& operator=(FTrackedValue&&) noexcept = default;
    ~FTrackedValue() { --Alive; }
    int32 Value;
};
int FTrackedValue::Alive = 0;

std::string MakeText(int32 Index) {
    return "value number " + std::to_string(Index) + " long enough to defeat small string optimization";
}

}  // namespace

TEST(TMap, StartsEmpty) {
    TMap<int32, int32> Map;
    EXPECT_EQ(Map.Num(), 0);
    EXPECT_TRUE(Map.IsEmpty());
    EXPECT_TRUE(Map.Find(1) == nullptr);
    EXPECT_FALSE(Map.Contains(1));
    EXPECT_EQ(Map.Remove(1), 0);
    EXPECT_TRUE(Map.begin() == Map.end());
}

TEST(TMap, AddAndFind) {
    TMap<int32, int32> Map;
    Map.Add(1, 10);
    Map.Add(2, 20);
    Map.Add(3, 30);
    EXPECT_EQ(Map.Num(), 3);
    ASSERT_NE(Map.Find(2), nullptr);
    EXPECT_EQ(*Map.Find(2), 20);
    EXPECT_TRUE(Map.Find(4) == nullptr);
    EXPECT_TRUE(Map.Contains(3));
    EXPECT_FALSE(Map.Contains(4));
}

TEST(TMap, AddExistingKeyReplacesValue) {
    TMap<int32, int32> Map;
    int32& First = Map.Add(1, 10);
    EXPECT_EQ(First, 10);
    int32& Second = Map.Add(1, 20);
    EXPECT_EQ(Second, 20);
    EXPECT_EQ(Map.Num(), 1);
    EXPECT_EQ(*Map.Find(1), 20);
}

TEST(TMap, FindAllowsMutation) {
    TMap<int32, int32> Map;
    Map.Add(1, 10);
    *Map.Find(1) = 99;
    EXPECT_EQ(*Map.Find(1), 99);
}

TEST(TMap, FindOrAddCreatesDefault) {
    TMap<int32, int32> Map;
    Map.FindOrAdd(5) += 3;
    Map.FindOrAdd(5) += 3;
    EXPECT_EQ(Map.Num(), 1);
    EXPECT_EQ(*Map.Find(5), 6);
}

TEST(TMap, FindRefAndFindChecked) {
    TMap<int32, int32> Map;
    Map.Add(1, 10);
    EXPECT_EQ(Map.FindRef(1), 10);
    EXPECT_EQ(Map.FindRef(2), 0);
    EXPECT_EQ(Map.FindChecked(1), 10);
    Map.FindChecked(1) = 11;
    const TMap<int32, int32>& ConstMap = Map;
    EXPECT_EQ(ConstMap.FindChecked(1), 11);
    ASSERT_NE(ConstMap.Find(1), nullptr);
    EXPECT_EQ(*ConstMap.Find(1), 11);
}

TEST(TMap, RemoveReturnsCount) {
    TMap<int32, int32> Map{{1, 10}, {2, 20}, {3, 30}};
    EXPECT_EQ(Map.Remove(2), 1);
    EXPECT_EQ(Map.Remove(2), 0);
    EXPECT_EQ(Map.Num(), 2);
    EXPECT_FALSE(Map.Contains(2));
    EXPECT_TRUE(Map.Contains(1));
    EXPECT_TRUE(Map.Contains(3));
}

TEST(TMap, RemoveAndCopyValueMovesValueOut) {
    TMap<int32, std::string> Map;
    Map.Add(1, MakeText(1));
    std::string Out;
    EXPECT_TRUE(Map.RemoveAndCopyValue(1, Out));
    EXPECT_EQ(Out, MakeText(1));
    EXPECT_EQ(Map.Num(), 0);
    EXPECT_FALSE(Map.RemoveAndCopyValue(1, Out));
}

TEST(TMap, IterationYieldsPairs) {
    TMap<int32, int32> Map;
    for (int32 I = 1; I <= 5; ++I) {
        Map.Add(I, I * 10);
    }
    Map.Remove(3);

    int32 KeySum = 0;
    int32 ValueSum = 0;
    int32 Count = 0;
    for (const auto& Pair : Map) {
        KeySum += Pair.Key;
        ValueSum += Pair.Value;
        ++Count;
    }
    EXPECT_EQ(Count, 4);
    EXPECT_EQ(KeySum, 1 + 2 + 4 + 5);
    EXPECT_EQ(ValueSum, 10 * (1 + 2 + 4 + 5));

    for (auto& Pair : Map) {
        Pair.Value += 1;
    }
    EXPECT_EQ(*Map.Find(1), 11);

    int32 Total = 0;
    for (const auto& [Key, Value] : Map) {
        Total += Key + Value;
    }
    EXPECT_EQ(Total, 12 + 124);
}

TEST(TMap, GrowthKeepsAllPairs) {
    TMap<int32, int32> Map;
    for (int32 I = 0; I < 1000; ++I) {
        Map.Add(I, I * 3);
    }
    EXPECT_EQ(Map.Num(), 1000);
    for (int32 I = 0; I < 1000; ++I) {
        ASSERT_NE(Map.Find(I), nullptr);
        EXPECT_EQ(*Map.Find(I), I * 3);
    }
}

TEST(TMap, NonTrivialValuesSurviveGrowth) {
    TMap<int32, std::string> Map;
    for (int32 I = 0; I < 500; ++I) {
        Map.Add(I, MakeText(I));
    }
    EXPECT_EQ(Map.Num(), 500);
    for (int32 I = 0; I < 500; ++I) {
        ASSERT_NE(Map.Find(I), nullptr);
        EXPECT_EQ(*Map.Find(I), MakeText(I));
    }
}

TEST(TMap, AddValueFromOwnElementAcrossGrowth) {
    TMap<int32, std::string> Map;
    Map.Add(0, MakeText(0));
    for (int32 I = 1; I < 200; ++I) {
        Map.Add(I, *Map.Find(0));
    }
    EXPECT_EQ(Map.Num(), 200);
    for (int32 I = 0; I < 200; ++I) {
        EXPECT_EQ(*Map.Find(I), MakeText(0));
    }
}

TEST(TMap, StringKeys) {
    TMap<FStringKey, int32> Map;
    Map.Add(FStringKey("one"), 1);
    Map.Add(FStringKey("two"), 2);
    Map.Add(FStringKey("one"), 11);
    EXPECT_EQ(Map.Num(), 2);
    EXPECT_EQ(Map.FindRef(FStringKey("one")), 11);
    EXPECT_EQ(Map.FindRef(FStringKey("two")), 2);
    EXPECT_FALSE(Map.Contains(FStringKey("three")));
    EXPECT_EQ(Map.Remove(FStringKey("one")), 1);
    EXPECT_FALSE(Map.Contains(FStringKey("one")));
}

TEST(TMap, InitializerListLastDuplicateWins) {
    TMap<int32, int32> Map{{1, 10}, {1, 20}, {2, 30}};
    EXPECT_EQ(Map.Num(), 2);
    EXPECT_EQ(*Map.Find(1), 20);
    EXPECT_EQ(*Map.Find(2), 30);
}

TEST(TMap, GetKeysAndValues) {
    TMap<int32, int32> Map{{1, 10}, {2, 20}, {3, 30}};
    const TArray<int32> Keys = Map.GetKeys();
    const TArray<int32> Values = Map.GetValues();
    ASSERT_EQ(Keys.Num(), 3);
    ASSERT_EQ(Values.Num(), 3);
    EXPECT_EQ(Keys[0] + Keys[1] + Keys[2], 6);
    EXPECT_EQ(Values[0] + Values[1] + Values[2], 60);
}

TEST(TMap, CopyIsIndependent) {
    TMap<int32, std::string> A;
    for (int32 I = 0; I < 20; ++I) {
        A.Add(I, MakeText(I));
    }
    TMap<int32, std::string> B(A);
    B.Add(0, "changed");
    B.Remove(1);
    EXPECT_EQ(*A.Find(0), MakeText(0));
    EXPECT_TRUE(A.Contains(1));
    EXPECT_EQ(*B.Find(0), "changed");
    EXPECT_FALSE(B.Contains(1));
    EXPECT_EQ(A.Num(), 20);
    EXPECT_EQ(B.Num(), 19);

    TMap<int32, std::string> C;
    C.Add(100, "old");
    C = A;
    EXPECT_EQ(C.Num(), 20);
    EXPECT_FALSE(C.Contains(100));
}

TEST(TMap, MoveEmptiesSource) {
    TMap<int32, std::string> A;
    for (int32 I = 0; I < 20; ++I) {
        A.Add(I, MakeText(I));
    }
    TMap<int32, std::string> B(std::move(A));
    EXPECT_EQ(B.Num(), 20);
    EXPECT_EQ(A.Num(), 0);
    EXPECT_FALSE(A.Contains(0));
    A.Add(1, "again");
    EXPECT_EQ(*A.Find(1), "again");

    TMap<int32, std::string> C;
    C = std::move(B);
    EXPECT_EQ(C.Num(), 20);
    EXPECT_EQ(B.Num(), 0);
    EXPECT_EQ(*C.Find(5), MakeText(5));
}

TEST(TMap, ResetEmptyAndReserve) {
    TMap<int32, int32> Map{{1, 10}, {2, 20}, {3, 30}};
    Map.Reset();
    EXPECT_EQ(Map.Num(), 0);
    EXPECT_FALSE(Map.Contains(1));
    Map.Add(4, 40);
    EXPECT_EQ(*Map.Find(4), 40);
    Map.Empty();
    EXPECT_EQ(Map.Num(), 0);
    Map.Reserve(300);
    for (int32 I = 0; I < 300; ++I) {
        Map.Add(I, I);
    }
    EXPECT_EQ(Map.Num(), 300);
    EXPECT_EQ(*Map.Find(299), 299);
}

TEST(TMap, ValueLifetimesBalanced) {
    FTrackedValue::Alive = 0;
    {
        TMap<int32, FTrackedValue> Map;
        for (int32 I = 0; I < 100; ++I) {
            Map.Add(I, FTrackedValue(I));
        }
        EXPECT_EQ(FTrackedValue::Alive, 100);
        Map.Remove(7);
        EXPECT_EQ(FTrackedValue::Alive, 99);
        Map.Add(8, FTrackedValue(800));
        EXPECT_EQ(FTrackedValue::Alive, 99);
        EXPECT_EQ(Map.Find(8)->Value, 800);
        Map.Reset();
        EXPECT_EQ(FTrackedValue::Alive, 0);
    }
    EXPECT_EQ(FTrackedValue::Alive, 0);
}

TEST(TMap, StressMatchesStdMap) {
    TMap<int32, int32> Map;
    std::map<int32, int32> Ref;
    uint32 State = 777u;
    auto Next = [&State]() {
        State = State * 1664525u + 1013904223u;
        return State >> 8;
    };
    for (int32 Step = 0; Step < 20000; ++Step) {
        const int32 Key = static_cast<int32>(Next() % 1000u);
        const uint32 Op = Next() % 3u;
        if (Op == 0u) {
            Map.Add(Key, Step);
            Ref[Key] = Step;
        } else if (Op == 1u) {
            EXPECT_EQ(Map.Remove(Key), static_cast<int32>(Ref.erase(Key)));
        } else {
            const int32* Found = Map.Find(Key);
            const auto It = Ref.find(Key);
            if (It == Ref.end()) {
                EXPECT_TRUE(Found == nullptr);
            } else {
                ASSERT_NE(Found, nullptr);
                EXPECT_EQ(*Found, It->second);
            }
        }
    }
    EXPECT_EQ(Map.Num(), static_cast<int32>(Ref.size()));
    for (const auto& Entry : Ref) {
        ASSERT_NE(Map.Find(Entry.first), nullptr);
        EXPECT_EQ(*Map.Find(Entry.first), Entry.second);
    }
}
