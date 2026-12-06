#include <gtest/gtest.h>

#include <string>

#include "Containers/Array.h"
#include "Containers/SparseArray.h"

namespace {

struct FLife {
    static int Alive;
    int Value;
    explicit FLife(int InValue = 0) : Value(InValue) { ++Alive; }
    FLife(const FLife& Other) : Value(Other.Value) { ++Alive; }
    FLife(FLife&& Other) noexcept : Value(Other.Value) { ++Alive; }
    FLife& operator=(const FLife&) = default;
    FLife& operator=(FLife&&) noexcept = default;
    ~FLife() { --Alive; }
};
int FLife::Alive = 0;

std::string MakeText(int32 Index) {
    return "element number " + std::to_string(Index) + " padded to defeat small string optimization";
}

}  // namespace

TEST(TSparseArray, StartsEmpty) {
    TSparseArray<int32> Arr;
    EXPECT_EQ(Arr.Num(), 0);
    EXPECT_TRUE(Arr.IsEmpty());
    EXPECT_EQ(Arr.GetMaxIndex(), 0);
    EXPECT_FALSE(Arr.IsValidIndex(0));
    EXPECT_TRUE(Arr.begin() == Arr.end());
}

TEST(TSparseArray, AddReturnsSequentialIndices) {
    TSparseArray<int32> Arr;
    EXPECT_EQ(Arr.Add(10), 0);
    EXPECT_EQ(Arr.Add(20), 1);
    EXPECT_EQ(Arr.Add(30), 2);
    EXPECT_EQ(Arr.Num(), 3);
    EXPECT_EQ(Arr[0], 10);
    EXPECT_EQ(Arr[1], 20);
    EXPECT_EQ(Arr[2], 30);
}

TEST(TSparseArray, RemoveLeavesHole) {
    TSparseArray<int32> Arr;
    for (int32 I = 0; I < 3; ++I) {
        Arr.Add(I);
    }
    Arr.RemoveAt(1);
    EXPECT_EQ(Arr.Num(), 2);
    EXPECT_EQ(Arr.GetMaxIndex(), 3);
    EXPECT_TRUE(Arr.IsValidIndex(0));
    EXPECT_FALSE(Arr.IsValidIndex(1));
    EXPECT_TRUE(Arr.IsValidIndex(2));
    EXPECT_EQ(Arr[2], 2);
}

TEST(TSparseArray, FreeListReusesLastRemovedFirst) {
    TSparseArray<int32> Arr;
    for (int32 I = 0; I < 4; ++I) {
        Arr.Add(I);
    }
    Arr.RemoveAt(1);
    Arr.RemoveAt(2);
    EXPECT_EQ(Arr.Num(), 2);
    EXPECT_EQ(Arr.GetMaxIndex(), 4);
    EXPECT_EQ(Arr.Add(100), 2);
    EXPECT_EQ(Arr.Add(101), 1);
    EXPECT_EQ(Arr.Add(102), 4);
    EXPECT_EQ(Arr[2], 100);
    EXPECT_EQ(Arr[1], 101);
    EXPECT_EQ(Arr[4], 102);
}

TEST(TSparseArray, IterationSkipsHoles) {
    TSparseArray<int32> Arr;
    for (int32 I = 0; I < 6; ++I) {
        Arr.Add(I * 10);
    }
    Arr.RemoveAt(1);
    Arr.RemoveAt(4);

    TArray<int32> Indices;
    TArray<int32> Values;
    for (auto It = Arr.begin(); It != Arr.end(); ++It) {
        Indices.Add(It.GetIndex());
        Values.Add(*It);
    }
    ASSERT_EQ(Indices.Num(), 4);
    EXPECT_EQ(Indices[0], 0);
    EXPECT_EQ(Indices[1], 2);
    EXPECT_EQ(Indices[2], 3);
    EXPECT_EQ(Indices[3], 5);
    EXPECT_EQ(Values[0], 0);
    EXPECT_EQ(Values[1], 20);
    EXPECT_EQ(Values[2], 30);
    EXPECT_EQ(Values[3], 50);

    int32 Sum = 0;
    for (int32 V : Arr) {
        Sum += V;
    }
    EXPECT_EQ(Sum, 100);
}

TEST(TSparseArray, ConstIteration) {
    TSparseArray<int32> Arr;
    for (int32 I = 1; I <= 4; ++I) {
        Arr.Add(I);
    }
    Arr.RemoveAt(0);
    const TSparseArray<int32>& ConstArr = Arr;
    int32 Sum = 0;
    for (const int32 V : ConstArr) {
        Sum += V;
    }
    EXPECT_EQ(Sum, 9);
}

TEST(TSparseArray, GrowthPreservesStrings) {
    TSparseArray<std::string> Arr;
    for (int32 I = 0; I < 1000; ++I) {
        EXPECT_EQ(Arr.Add(MakeText(I)), I);
    }
    EXPECT_EQ(Arr.Num(), 1000);
    for (int32 I = 0; I < 1000; ++I) {
        EXPECT_EQ(Arr[I], MakeText(I));
    }
}

TEST(TSparseArray, EmplaceConstructsInPlace) {
    TSparseArray<std::string> Arr;
    const int32 Index = Arr.Emplace(3, 'x');
    EXPECT_EQ(Arr[Index], "xxx");
}

TEST(TSparseArray, AddOwnElementAcrossGrowth) {
    TSparseArray<std::string> Arr;
    Arr.Add(MakeText(7));
    for (int32 I = 0; I < 100; ++I) {
        Arr.Add(Arr[0]);
    }
    EXPECT_EQ(Arr.Num(), 101);
    for (int32 I = 0; I < 101; ++I) {
        EXPECT_EQ(Arr[I], MakeText(7));
    }
}

TEST(TSparseArray, DestructorsRunExactlyOnce) {
    FLife::Alive = 0;
    {
        TSparseArray<FLife> Arr;
        for (int32 I = 0; I < 5; ++I) {
            Arr.Emplace(I);
        }
        EXPECT_EQ(FLife::Alive, 5);
        Arr.RemoveAt(2);
        EXPECT_EQ(FLife::Alive, 4);
        Arr.Reset();
        EXPECT_EQ(FLife::Alive, 0);
        Arr.Emplace(1);
        Arr.Emplace(2);
        Arr.Emplace(3);
        EXPECT_EQ(FLife::Alive, 3);
    }
    EXPECT_EQ(FLife::Alive, 0);
}

TEST(TSparseArray, RelocationKeepsLifetimesBalanced) {
    FLife::Alive = 0;
    {
        TSparseArray<FLife> Arr;
        for (int32 I = 0; I < 100; ++I) {
            Arr.Emplace(I);
        }
        EXPECT_EQ(FLife::Alive, 100);
        EXPECT_EQ(Arr[99].Value, 99);
    }
    EXPECT_EQ(FLife::Alive, 0);
}

TEST(TSparseArray, CopyPreservesIndicesAndHoles) {
    TSparseArray<std::string> A;
    for (int32 I = 0; I < 4; ++I) {
        A.Add(MakeText(I));
    }
    A.RemoveAt(2);

    TSparseArray<std::string> B(A);
    EXPECT_EQ(B.Num(), 3);
    EXPECT_EQ(B.GetMaxIndex(), 4);
    EXPECT_FALSE(B.IsValidIndex(2));
    EXPECT_EQ(B[3], MakeText(3));

    B[0] = "changed";
    EXPECT_EQ(A[0], MakeText(0));
    EXPECT_EQ(B.Add("new"), 2);

    TSparseArray<std::string> C;
    C.Add("old");
    C = A;
    EXPECT_EQ(C.Num(), 3);
    EXPECT_EQ(C[1], MakeText(1));
}

TEST(TSparseArray, MoveEmptiesSource) {
    TSparseArray<std::string> A;
    for (int32 I = 0; I < 3; ++I) {
        A.Add(MakeText(I));
    }
    TSparseArray<std::string> B(std::move(A));
    EXPECT_EQ(B.Num(), 3);
    EXPECT_EQ(A.Num(), 0);
    EXPECT_TRUE(A.IsEmpty());
    EXPECT_EQ(B[2], MakeText(2));

    EXPECT_EQ(A.Add("again"), 0);

    TSparseArray<std::string> C;
    C = std::move(B);
    EXPECT_EQ(C.Num(), 3);
    EXPECT_EQ(B.Num(), 0);
    EXPECT_EQ(C[1], MakeText(1));
}

TEST(TSparseArray, ReserveKeepsElements) {
    TSparseArray<std::string> Arr;
    for (int32 I = 0; I < 3; ++I) {
        Arr.Add(MakeText(I));
    }
    Arr.Reserve(100);
    EXPECT_GE(Arr.Max(), 100);
    EXPECT_EQ(Arr.Num(), 3);
    EXPECT_EQ(Arr[1], MakeText(1));
    EXPECT_EQ(Arr.Add("next"), 3);
}

TEST(TSparseArray, ResetThenReuse) {
    TSparseArray<int32> Arr;
    Arr.Add(1);
    Arr.Add(2);
    Arr.Add(3);
    Arr.Reset();
    EXPECT_EQ(Arr.Num(), 0);
    EXPECT_EQ(Arr.GetMaxIndex(), 0);
    EXPECT_EQ(Arr.Add(9), 0);
    EXPECT_EQ(Arr[0], 9);
}
