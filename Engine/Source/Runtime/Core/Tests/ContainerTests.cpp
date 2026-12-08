#include <gtest/gtest.h>

#include <memory>
#include <string>

#include "Containers/Array.h"
#include "Containers/LString.h"
#include "Containers/Optional.h"
#include "Templates/SmartPointers.h"

namespace {

struct FTracked {
    static int Alive;
    int Value;
    explicit FTracked(int InValue = 0) : Value(InValue) { ++Alive; }
    FTracked(const FTracked& Other) : Value(Other.Value) { ++Alive; }
    FTracked(FTracked&& Other) noexcept : Value(Other.Value) { ++Alive; }
    FTracked& operator=(const FTracked&) = default;
    FTracked& operator=(FTracked&&) noexcept = default;
    ~FTracked() { --Alive; }
};
int FTracked::Alive = 0;

}  // namespace

TEST(TArray, StartsEmpty) {
    TArray<int32> Arr;
    EXPECT_EQ(Arr.Num(), 0);
    EXPECT_TRUE(Arr.IsEmpty());
    EXPECT_TRUE(Arr.GetData() == nullptr);
}

TEST(TArray, AddReturnsIndexAndStoresValues) {
    TArray<int32> Arr;
    EXPECT_EQ(Arr.Add(10), 0);
    EXPECT_EQ(Arr.Add(20), 1);
    EXPECT_EQ(Arr.Num(), 2);
    EXPECT_EQ(Arr[0], 10);
    EXPECT_EQ(Arr[1], 20);
    EXPECT_EQ(Arr.Last(), 20);
}

TEST(TArray, InitializerList) {
    TArray<int32> Arr = {1, 2, 3};
    EXPECT_EQ(Arr.Num(), 3);
    EXPECT_EQ(Arr[2], 3);
}

TEST(TArray, GrowthKeepsAllValues) {
    TArray<int32> Arr;
    for (int32 i = 0; i < 1000; ++i) {
        Arr.Add(i);
    }
    ASSERT_EQ(Arr.Num(), 1000);
    for (int32 i = 0; i < 1000; ++i) {
        EXPECT_EQ(Arr[i], i);
    }
}

TEST(TArray, InsertAtFrontMiddleAndEnd) {
    TArray<int32> Arr = {1, 2, 4};
    Arr.Insert(3, 2);
    Arr.Insert(0, 0);
    Arr.Insert(5, Arr.Num());
    ASSERT_EQ(Arr.Num(), 6);
    for (int32 i = 0; i < 6; ++i) {
        EXPECT_EQ(Arr[i], i);
    }
}

TEST(TArray, RemoveAtKeepsOrder) {
    TArray<int32> Arr = {1, 2, 3, 4, 5};
    Arr.RemoveAt(1);
    EXPECT_EQ(Arr.Num(), 4);
    EXPECT_EQ(Arr[1], 3);
    Arr.RemoveAt(1, 2);
    ASSERT_EQ(Arr.Num(), 2);
    EXPECT_EQ(Arr[0], 1);
    EXPECT_EQ(Arr[1], 5);
}

TEST(TArray, RemoveAtSwapMovesLastIntoGap) {
    TArray<int32> Arr = {1, 2, 3, 4};
    Arr.RemoveAtSwap(0);
    ASSERT_EQ(Arr.Num(), 3);
    EXPECT_EQ(Arr[0], 4);
    EXPECT_EQ(Arr[1], 2);
    EXPECT_EQ(Arr[2], 3);
}

TEST(TArray, RemoveDeletesAllMatches) {
    TArray<int32> Arr = {1, 2, 1, 3, 1};
    EXPECT_EQ(Arr.Remove(1), 3);
    ASSERT_EQ(Arr.Num(), 2);
    EXPECT_EQ(Arr[0], 2);
    EXPECT_EQ(Arr[1], 3);
}

TEST(TArray, FindContainsAndAddUnique) {
    TArray<int32> Arr = {5, 6, 7};
    EXPECT_EQ(Arr.Find(6), 1);
    EXPECT_EQ(Arr.Find(99), INDEX_NONE);
    EXPECT_TRUE(Arr.Contains(7));
    EXPECT_FALSE(Arr.Contains(8));
    EXPECT_EQ(Arr.AddUnique(6), 1);
    EXPECT_EQ(Arr.Num(), 3);
    EXPECT_EQ(Arr.AddUnique(8), 3);
    EXPECT_EQ(Arr.Num(), 4);
}

TEST(TArray, FindByPredicateReturnsPointer) {
    TArray<int32> Arr = {1, 2, 3, 4};
    int32* Found = Arr.FindByPredicate([](int32 Value) { return Value > 2; });
    ASSERT_TRUE(Found != nullptr);
    EXPECT_EQ(*Found, 3);
    EXPECT_TRUE(Arr.FindByPredicate([](int32 Value) { return Value > 10; }) == nullptr);
}

TEST(TArray, PopReturnsLast) {
    TArray<int32> Arr = {1, 2, 3};
    EXPECT_EQ(Arr.Pop(), 3);
    EXPECT_EQ(Arr.Num(), 2);
}

TEST(TArray, AppendCopiesElements) {
    TArray<int32> A = {1, 2};
    TArray<int32> B = {3, 4};
    A.Append(B);
    ASSERT_EQ(A.Num(), 4);
    EXPECT_EQ(A[3], 4);
    EXPECT_EQ(B.Num(), 2);
}

TEST(TArray, CopyIsDeep) {
    TArray<int32> A = {1, 2, 3};
    TArray<int32> B = A;
    B[0] = 99;
    EXPECT_EQ(A[0], 1);
    EXPECT_EQ(B[0], 99);
}

TEST(TArray, MoveStealsStorage) {
    TArray<int32> A = {1, 2, 3};
    TArray<int32> B = std::move(A);
    EXPECT_EQ(B.Num(), 3);
    EXPECT_EQ(A.Num(), 0);
    TArray<int32> C;
    C = std::move(B);
    EXPECT_EQ(C.Num(), 3);
    EXPECT_EQ(B.Num(), 0);
}

TEST(TArray, SetNumGrowsWithZeroAndShrinks) {
    TArray<int32> Arr;
    Arr.SetNum(3);
    ASSERT_EQ(Arr.Num(), 3);
    EXPECT_EQ(Arr[0], 0);
    EXPECT_EQ(Arr[2], 0);
    Arr.SetNum(1);
    EXPECT_EQ(Arr.Num(), 1);
}

TEST(TArray, ResetKeepsCapacityEmptyFreesIt) {
    TArray<int32> Arr;
    Arr.Reserve(10);
    Arr.Add(1);
    Arr.Reset();
    EXPECT_EQ(Arr.Num(), 0);
    EXPECT_GE(Arr.Max(), 10);
    Arr.Empty();
    EXPECT_EQ(Arr.Max(), 0);
    EXPECT_TRUE(Arr.GetData() == nullptr);
}

TEST(TArray, SortAscendingAndCustom) {
    TArray<int32> Arr = {3, 1, 2};
    Arr.Sort();
    EXPECT_EQ(Arr[0], 1);
    EXPECT_EQ(Arr[2], 3);
    Arr.Sort([](int32 A, int32 B) { return A > B; });
    EXPECT_EQ(Arr[0], 3);
    EXPECT_EQ(Arr[2], 1);
}

TEST(TArray, RangeFor) {
    TArray<int32> Arr = {1, 2, 3, 4};
    int32 Sum = 0;
    for (int32 Value : Arr) {
        Sum += Value;
    }
    EXPECT_EQ(Sum, 10);
}

TEST(TArray, DestroysAllElements) {
    {
        TArray<FTracked> Arr;
        for (int32 i = 0; i < 50; ++i) {
            Arr.Emplace(i);
        }
        EXPECT_EQ(FTracked::Alive, 50);
        Arr.RemoveAt(0, 10);
        EXPECT_EQ(FTracked::Alive, 40);
        TArray<FTracked> Copy = Arr;
        EXPECT_EQ(FTracked::Alive, 80);
    }
    EXPECT_EQ(FTracked::Alive, 0);
}

TEST(TArray, AddOfOwnElementSurvivesReallocation) {
    TArray<std::string> Arr;
    Arr.Add(std::string("a long string that does not fit small string optimization"));
    while (Arr.Num() < Arr.Max()) {
        Arr.Add(std::string("x"));
    }
    Arr.Add(Arr[0]);
    EXPECT_EQ(Arr.Last(), Arr[0]);
}

TEST(TArray, HoldsMoveOnlyElements) {
    TArray<std::unique_ptr<int32>> Arr;
    for (int32 i = 0; i < 20; ++i) {
        Arr.Add(std::make_unique<int32>(i));
    }
    EXPECT_EQ(Arr.Num(), 20);
    EXPECT_EQ(*Arr[19], 19);
    Arr.RemoveAt(0);
    EXPECT_EQ(*Arr[0], 1);
}

TEST(TArrayDeathTest, OutOfRangeAccessAborts) {
    TArray<int32> Arr = {1, 2, 3};
    EXPECT_DEATH((void)Arr[5], "check failed");
}

TEST(TOptional, DefaultIsUnset) {
    TOptional<int32> Value;
    EXPECT_FALSE(Value.IsSet());
    EXPECT_FALSE(static_cast<bool>(Value));
}

TEST(TOptional, HoldsAndResets) {
    TOptional<int32> Value(7);
    EXPECT_TRUE(Value.IsSet());
    EXPECT_EQ(Value.GetValue(), 7);
    Value.Reset();
    EXPECT_FALSE(Value.IsSet());
}

TEST(TOptional, GetWithDefault) {
    TOptional<int32> Empty;
    TOptional<int32> Full(3);
    EXPECT_EQ(Empty.Get(9), 9);
    EXPECT_EQ(Full.Get(9), 3);
}

TEST(TOptional, EmplaceConstructsInPlace) {
    TOptional<std::string> Value;
    Value.Emplace(3, 'x');
    EXPECT_EQ(Value.GetValue(), "xxx");
}

TEST(TOptionalDeathTest, GetValueOnUnsetAborts) {
    TOptional<int32> Value;
    EXPECT_DEATH((void)Value.GetValue(), "check failed");
}

TEST(SmartPointers, SharedPtrCountsReferences) {
    TSharedPtr<int32> A = MakeShared<int32>(5);
    TSharedPtr<int32> B = A;
    EXPECT_EQ(A.use_count(), 2);
    EXPECT_EQ(*B, 5);
}

TEST(SmartPointers, WeakPtrExpires) {
    TWeakPtr<int32> Weak;
    {
        TSharedPtr<int32> Strong = MakeShared<int32>(1);
        Weak = Strong;
        EXPECT_FALSE(Weak.expired());
    }
    EXPECT_TRUE(Weak.expired());
}

TEST(SmartPointers, UniquePtrOwnsObject) {
    TUniquePtr<FTracked> Pointer = MakeUnique<FTracked>(3);
    EXPECT_EQ(FTracked::Alive, 1);
    Pointer.reset();
    EXPECT_EQ(FTracked::Alive, 0);
}

TEST(TArray, SetNumZeroFillsTrivialTypesEvenWhenCapacityHoldsOldData) {
    TArray<uint8> Bytes;
    for (int32 Index = 0; Index < 64; ++Index) {
        Bytes.Add(0xFF);
    }
    Bytes.Reset();  // keeps the memory, which still holds 0xFF
    Bytes.SetNum(64);
    ASSERT_EQ(Bytes.Num(), 64);
    for (int32 Index = 0; Index < 64; ++Index) {
        ASSERT_EQ(Bytes[Index], 0);
    }
}

TEST(TArray, SetNumGrowKeepsExistingAndZeroFillsNewTail) {
    TArray<int32> Values;
    Values.Add(7);
    Values.Add(8);
    Values.SetNum(5);
    ASSERT_EQ(Values.Num(), 5);
    EXPECT_EQ(Values[0], 7);
    EXPECT_EQ(Values[1], 8);
    EXPECT_EQ(Values[2], 0);
    EXPECT_EQ(Values[4], 0);
}

TEST(TArray, SetNumZeroFillsFloatsAndPointersAndEnums) {
    TArray<float> Floats;
    Floats.SetNum(3);
    EXPECT_FLOAT_EQ(Floats[2], 0.0f);
    TArray<int*> Pointers;
    Pointers.SetNum(3);
    EXPECT_TRUE(Pointers[1] == nullptr);
}

TEST(TArray, SetNumToZeroAndSameSizeAreNoOps) {
    TArray<uint8> Bytes;
    Bytes.SetNum(0);
    EXPECT_EQ(Bytes.Num(), 0);
    Bytes.SetNum(4);
    Bytes.SetNum(4);
    EXPECT_EQ(Bytes.Num(), 4);
}

TEST(TArray, SetNumStillConstructsNonTrivialTypes) {
    TArray<LString> Texts;
    Texts.SetNum(3);
    ASSERT_EQ(Texts.Num(), 3);
    EXPECT_TRUE(Texts[0].IsEmpty());
    Texts[2] = "x";
    Texts.SetNum(1);
    EXPECT_EQ(Texts.Num(), 1);
}
