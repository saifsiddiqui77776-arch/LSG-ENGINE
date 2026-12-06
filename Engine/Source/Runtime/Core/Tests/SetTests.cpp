#include <gtest/gtest.h>

#include <set>
#include <string>
#include <utility>

#include "Containers/Array.h"
#include "Containers/Set.h"

namespace {

// Element with a separate key, to test custom KeyFuncs (the same trick TMap will use).
struct FEntry {
    FEntry(int32 InKey, int32 InPayload) : Key(InKey), Payload(InPayload) {}
    int32 Key;
    int32 Payload;
};

struct FEntryKeyFuncs {
    using KeyType = int32;
    static const int32& GetKey(const FEntry& Entry) { return Entry.Key; }
    static bool Matches(const int32& A, const int32& B) { return A == B; }
    static uint32 GetKeyHash(const int32& Key) { return ::GetTypeHash(Key); }
};

// Every instance hashes to the same value, so everything lands in one bucket chain.
struct FBadHash {
    explicit FBadHash(int32 InValue = 0) : Value(InValue) {}
    bool operator==(const FBadHash& Other) const { return Value == Other.Value; }
    int32 Value;
};
inline uint32 GetTypeHash(const FBadHash&) {
    return 7u;
}

struct FStringKey {
    explicit FStringKey(std::string InText) : Text(std::move(InText)) {}
    bool operator==(const FStringKey& Other) const { return Text == Other.Text; }
    std::string Text;
};
inline uint32 GetTypeHash(const FStringKey& Key) {
    return HashCString(Key.Text.c_str());
}

struct FTrackedKey {
    static int Alive;
    explicit FTrackedKey(int32 InValue = 0) : Value(InValue) { ++Alive; }
    FTrackedKey(const FTrackedKey& Other) : Value(Other.Value) { ++Alive; }
    FTrackedKey(FTrackedKey&& Other) noexcept : Value(Other.Value) { ++Alive; }
    FTrackedKey& operator=(const FTrackedKey&) = default;
    FTrackedKey& operator=(FTrackedKey&&) noexcept = default;
    ~FTrackedKey() { --Alive; }
    bool operator==(const FTrackedKey& Other) const { return Value == Other.Value; }
    int32 Value;
};
int FTrackedKey::Alive = 0;
inline uint32 GetTypeHash(const FTrackedKey& Key) {
    return ::GetTypeHash(Key.Value);
}

}  // namespace

TEST(TSet, StartsEmpty) {
    TSet<int32> Set;
    EXPECT_EQ(Set.Num(), 0);
    EXPECT_TRUE(Set.IsEmpty());
    EXPECT_FALSE(Set.Contains(1));
    EXPECT_EQ(Set.Remove(1), 0);
    EXPECT_TRUE(Set.Find(1) == nullptr);
    EXPECT_TRUE(Set.begin() == Set.end());
}

TEST(TSet, AddAndContains) {
    TSet<int32> Set;
    Set.Add(10);
    Set.Add(20);
    Set.Add(30);
    EXPECT_EQ(Set.Num(), 3);
    EXPECT_TRUE(Set.Contains(10));
    EXPECT_TRUE(Set.Contains(20));
    EXPECT_TRUE(Set.Contains(30));
    EXPECT_FALSE(Set.Contains(40));
}

TEST(TSet, DuplicateAddKeepsOneElement) {
    TSet<int32> Set;
    bool bAlready = true;
    const int32 First = Set.Add(5, &bAlready);
    EXPECT_FALSE(bAlready);
    const int32 Second = Set.Add(5, &bAlready);
    EXPECT_TRUE(bAlready);
    EXPECT_EQ(First, Second);
    EXPECT_EQ(Set.Num(), 1);
}

TEST(TSet, DuplicateKeyReplacesElement) {
    TSet<FEntry, FEntryKeyFuncs> Set;
    Set.Add(FEntry(1, 10));
    Set.Add(FEntry(1, 20));
    EXPECT_EQ(Set.Num(), 1);
    const FEntry* Found = Set.Find(1);
    ASSERT_NE(Found, nullptr);
    EXPECT_EQ(Found->Payload, 20);
}

TEST(TSet, EmplaceAndFindMutate) {
    TSet<FEntry, FEntryKeyFuncs> Set;
    Set.Emplace(2, 5);
    Set.Emplace(3, 6);
    ASSERT_NE(Set.Find(2), nullptr);
    Set.Find(2)->Payload = 99;
    EXPECT_EQ(Set.Find(2)->Payload, 99);
    EXPECT_EQ(Set.Find(3)->Payload, 6);
    EXPECT_TRUE(Set.Find(4) == nullptr);
}

TEST(TSet, RemoveReturnsCount) {
    TSet<int32> Set{1, 2, 3};
    EXPECT_EQ(Set.Remove(2), 1);
    EXPECT_EQ(Set.Remove(2), 0);
    EXPECT_EQ(Set.Num(), 2);
    EXPECT_FALSE(Set.Contains(2));
    EXPECT_TRUE(Set.Contains(1));
    EXPECT_TRUE(Set.Contains(3));
}

TEST(TSet, GrowthKeepsAllElements) {
    TSet<int32> Set;
    for (int32 I = 0; I < 1000; ++I) {
        Set.Add(I * 7);
    }
    EXPECT_EQ(Set.Num(), 1000);
    for (int32 I = 0; I < 1000; ++I) {
        EXPECT_TRUE(Set.Contains(I * 7));
        EXPECT_FALSE(Set.Contains(I * 7 + 1));
    }
}

TEST(TSet, CollidingHashesStillWork) {
    TSet<FBadHash> Set;
    for (int32 I = 0; I < 50; ++I) {
        Set.Add(FBadHash(I));
    }
    EXPECT_EQ(Set.Num(), 50);
    EXPECT_EQ(Set.Remove(FBadHash(25)), 1);
    EXPECT_EQ(Set.Remove(FBadHash(49)), 1);
    EXPECT_EQ(Set.Remove(FBadHash(0)), 1);
    EXPECT_EQ(Set.Num(), 47);
    for (int32 I = 0; I < 50; ++I) {
        const bool bRemoved = (I == 25 || I == 49 || I == 0);
        EXPECT_EQ(Set.Contains(FBadHash(I)), !bRemoved);
    }
}

TEST(TSet, IterationVisitsEachElementOnce) {
    TSet<int32> Set;
    for (int32 I = 1; I <= 10; ++I) {
        Set.Add(I);
    }
    Set.Remove(3);
    Set.Remove(8);
    int32 Sum = 0;
    int32 Count = 0;
    for (int32 V : Set) {
        Sum += V;
        ++Count;
    }
    EXPECT_EQ(Count, 8);
    EXPECT_EQ(Sum, 55 - 3 - 8);

    const TSet<int32>& ConstSet = Set;
    int32 ConstSum = 0;
    for (const int32 V : ConstSet) {
        ConstSum += V;
    }
    EXPECT_EQ(ConstSum, Sum);
}

TEST(TSet, IdsAreStable) {
    TSet<int32> Set;
    const int32 IdA = Set.Add(7);
    const int32 IdB = Set.Add(8);
    for (int32 I = 100; I < 200; ++I) {
        Set.Add(I);
    }
    EXPECT_TRUE(Set.IsValidId(IdA));
    EXPECT_EQ(Set[IdA], 7);
    EXPECT_EQ(Set[IdB], 8);
    EXPECT_EQ(Set.FindId(7), IdA);
    EXPECT_EQ(Set.FindId(8), IdB);
    EXPECT_EQ(Set.FindId(9999), INDEX_NONE);
    Set.Remove(7);
    EXPECT_FALSE(Set.IsValidId(IdA));
}

TEST(TSet, InitializerListIgnoresDuplicates) {
    TSet<int32> Set{1, 2, 2, 3, 3, 3};
    EXPECT_EQ(Set.Num(), 3);
}

TEST(TSet, StringKeys) {
    TSet<FStringKey> Set;
    Set.Add(FStringKey("alpha"));
    Set.Add(FStringKey("beta"));
    Set.Add(FStringKey("alpha"));
    EXPECT_EQ(Set.Num(), 2);
    EXPECT_TRUE(Set.Contains(FStringKey("alpha")));
    EXPECT_TRUE(Set.Contains(FStringKey("beta")));
    EXPECT_FALSE(Set.Contains(FStringKey("gamma")));
    EXPECT_EQ(Set.Remove(FStringKey("alpha")), 1);
    EXPECT_FALSE(Set.Contains(FStringKey("alpha")));
}

TEST(TSet, AddOwnElementIsSafe) {
    TSet<FStringKey> Set;
    Set.Add(FStringKey("alpha"));
    for (int32 I = 0; I < 200; ++I) {
        Set.Add(FStringKey("k" + std::to_string(I)));
    }
    const FStringKey* Own = Set.Find(FStringKey("alpha"));
    ASSERT_NE(Own, nullptr);
    Set.Add(*Own);
    EXPECT_EQ(Set.Num(), 201);
    EXPECT_TRUE(Set.Contains(FStringKey("alpha")));
}

TEST(TSet, CopyIsIndependent) {
    TSet<int32> A{1, 2, 3};
    TSet<int32> B(A);
    B.Add(4);
    B.Remove(1);
    EXPECT_EQ(A.Num(), 3);
    EXPECT_TRUE(A.Contains(1));
    EXPECT_FALSE(A.Contains(4));
    EXPECT_EQ(B.Num(), 3);
    EXPECT_FALSE(B.Contains(1));
    EXPECT_TRUE(B.Contains(4));

    TSet<int32> C;
    C.Add(100);
    C = A;
    EXPECT_EQ(C.Num(), 3);
    EXPECT_FALSE(C.Contains(100));
    EXPECT_TRUE(C.Contains(2));
}

TEST(TSet, MoveEmptiesSource) {
    TSet<FStringKey> A;
    for (int32 I = 0; I < 20; ++I) {
        A.Add(FStringKey("item" + std::to_string(I)));
    }
    TSet<FStringKey> B(std::move(A));
    EXPECT_EQ(B.Num(), 20);
    EXPECT_EQ(A.Num(), 0);
    EXPECT_FALSE(A.Contains(FStringKey("item0")));
    EXPECT_TRUE(B.Contains(FStringKey("item19")));
    A.Add(FStringKey("again"));
    EXPECT_TRUE(A.Contains(FStringKey("again")));

    TSet<FStringKey> C;
    C = std::move(B);
    EXPECT_EQ(C.Num(), 20);
    EXPECT_EQ(B.Num(), 0);
    EXPECT_TRUE(C.Contains(FStringKey("item5")));
}

TEST(TSet, ResetAndEmptyAllowReuse) {
    TSet<int32> Set{1, 2, 3};
    Set.Reset();
    EXPECT_EQ(Set.Num(), 0);
    EXPECT_FALSE(Set.Contains(1));
    Set.Add(9);
    EXPECT_TRUE(Set.Contains(9));
    Set.Empty();
    EXPECT_EQ(Set.Num(), 0);
    EXPECT_FALSE(Set.Contains(9));
    Set.Add(10);
    EXPECT_TRUE(Set.Contains(10));
}

TEST(TSet, ReserveThenAdd) {
    TSet<int32> Set;
    Set.Reserve(500);
    for (int32 I = 0; I < 500; ++I) {
        Set.Add(I);
    }
    EXPECT_EQ(Set.Num(), 500);
    for (int32 I = 0; I < 500; ++I) {
        EXPECT_TRUE(Set.Contains(I));
    }
}

TEST(TSet, ArrayCopiesAllElements) {
    TSet<int32> Set{1, 2, 3};
    const TArray<int32> Items = Set.Array();
    ASSERT_EQ(Items.Num(), 3);
    EXPECT_EQ(Items[0] + Items[1] + Items[2], 6);
}

TEST(TSet, DestructorsBalanced) {
    FTrackedKey::Alive = 0;
    {
        TSet<FTrackedKey> Set;
        for (int32 I = 0; I < 100; ++I) {
            Set.Add(FTrackedKey(I));
        }
        EXPECT_EQ(FTrackedKey::Alive, 100);
        Set.Remove(FTrackedKey(5));
        EXPECT_EQ(FTrackedKey::Alive, 99);
        Set.Reset();
        EXPECT_EQ(FTrackedKey::Alive, 0);
        Set.Add(FTrackedKey(1));
        EXPECT_EQ(FTrackedKey::Alive, 1);
    }
    EXPECT_EQ(FTrackedKey::Alive, 0);
}

TEST(TSet, StressMatchesStdSet) {
    TSet<int32> Set;
    std::set<int32> Ref;
    uint32 State = 12345u;
    auto Next = [&State]() {
        State = State * 1664525u + 1013904223u;
        return State >> 8;
    };
    for (int32 Step = 0; Step < 20000; ++Step) {
        const int32 Key = static_cast<int32>(Next() % 1000u);
        const uint32 Op = Next() % 3u;
        if (Op == 0u) {
            Set.Add(Key);
            Ref.insert(Key);
        } else if (Op == 1u) {
            EXPECT_EQ(Set.Remove(Key), static_cast<int32>(Ref.erase(Key)));
        } else {
            EXPECT_EQ(Set.Contains(Key), Ref.count(Key) == 1u);
        }
    }
    EXPECT_EQ(Set.Num(), static_cast<int32>(Ref.size()));
    for (const int32 Key : Ref) {
        EXPECT_TRUE(Set.Contains(Key));
    }
    int32 Visited = 0;
    for (const int32 Value : Set) {
        EXPECT_EQ(Ref.count(Value), 1u);
        ++Visited;
    }
    EXPECT_EQ(Visited, Set.Num());
}
