#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <type_traits>
#include <utility>

#include "Containers/Variant.h"

namespace {

struct FTracked {
    static int Alive;
    explicit FTracked(int32 InValue = 0) : Value(InValue) { ++Alive; }
    FTracked(const FTracked& Other) : Value(Other.Value) { ++Alive; }
    FTracked(FTracked&& Other) noexcept : Value(Other.Value) { ++Alive; }
    FTracked& operator=(const FTracked&) = default;
    FTracked& operator=(FTracked&&) noexcept = default;
    ~FTracked() { --Alive; }
    int32 Value;
};
int FTracked::Alive = 0;

struct FDescribe {
    std::string operator()(int32 Value) const { return "int:" + std::to_string(Value); }
    std::string operator()(float) const { return "float"; }
    std::string operator()(const std::string& Value) const { return "str:" + Value; }
};

std::string MakeText(int32 Index) {
    return "variant text " + std::to_string(Index) + " long enough to defeat small string optimization";
}

using FMixed = TVariant<int32, float, std::string>;

}  // namespace

TEST(TVariant, DefaultHoldsFirstAlternative) {
    FMixed V;
    EXPECT_EQ(V.GetIndex(), 0);
    EXPECT_TRUE(V.IsType<int32>());
    EXPECT_EQ(V.Get<int32>(), 0);
}

TEST(TVariant, ConstructFromValueSelectsAlternative) {
    FMixed A(42);
    FMixed B(1.5f);
    FMixed C(MakeText(1));
    EXPECT_EQ(A.GetIndex(), 0);
    EXPECT_EQ(B.GetIndex(), 1);
    EXPECT_EQ(C.GetIndex(), 2);
    EXPECT_EQ(A.Get<int32>(), 42);
    EXPECT_EQ(B.Get<float>(), 1.5f);
    EXPECT_EQ(C.Get<std::string>(), MakeText(1));
}

TEST(TVariant, InPlaceConstruction) {
    TVariant<int32, std::string> V(TInPlaceType<std::string>(), 3, 'x');
    EXPECT_TRUE(V.IsType<std::string>());
    EXPECT_EQ(V.Get<std::string>(), "xxx");
}

TEST(TVariant, TryGetReturnsNullForOtherType) {
    FMixed V(7);
    ASSERT_NE(V.TryGet<int32>(), nullptr);
    EXPECT_EQ(*V.TryGet<int32>(), 7);
    EXPECT_TRUE(V.TryGet<float>() == nullptr);
    EXPECT_TRUE(V.TryGet<std::string>() == nullptr);
    const FMixed& ConstV = V;
    ASSERT_NE(ConstV.TryGet<int32>(), nullptr);
    EXPECT_TRUE(ConstV.TryGet<float>() == nullptr);
}

TEST(TVariant, GetAllowsMutation) {
    FMixed V(MakeText(2));
    V.Get<std::string>() += "!";
    EXPECT_EQ(V.Get<std::string>(), MakeText(2) + "!");
}

TEST(TVariant, AssignFromValueChangesAlternative) {
    FMixed V(1);
    V = MakeText(3);
    EXPECT_TRUE(V.IsType<std::string>());
    EXPECT_EQ(V.Get<std::string>(), MakeText(3));
    V = 2.5f;
    EXPECT_TRUE(V.IsType<float>());
    EXPECT_EQ(V.Get<float>(), 2.5f);
    V = 9;
    EXPECT_TRUE(V.IsType<int32>());
    EXPECT_EQ(V.Get<int32>(), 9);
}

TEST(TVariant, EmplaceReturnsNewValue) {
    FMixed V;
    std::string& Text = V.Emplace<std::string>(4, 'z');
    EXPECT_EQ(Text, "zzzz");
    EXPECT_TRUE(V.IsType<std::string>());
}

TEST(TVariant, EmplaceFromOwnValueIsSafe) {
    FMixed V(MakeText(4));
    V.Emplace<std::string>(V.Get<std::string>());
    EXPECT_EQ(V.Get<std::string>(), MakeText(4));
    V.Emplace<std::string>(V.Get<std::string>() + "?");
    EXPECT_EQ(V.Get<std::string>(), MakeText(4) + "?");
}

TEST(TVariant, CopyIsIndependent) {
    FMixed A(MakeText(5));
    FMixed B(A);
    B.Get<std::string>() = "changed";
    EXPECT_EQ(A.Get<std::string>(), MakeText(5));
    EXPECT_EQ(B.Get<std::string>(), "changed");

    FMixed C(3);
    C = A;
    EXPECT_TRUE(C.IsType<std::string>());
    EXPECT_EQ(C.Get<std::string>(), MakeText(5));
}

TEST(TVariant, MoveTransfersValue) {
    FMixed A(MakeText(6));
    FMixed B(std::move(A));
    EXPECT_EQ(B.Get<std::string>(), MakeText(6));

    FMixed C(1);
    C = std::move(B);
    EXPECT_TRUE(C.IsType<std::string>());
    EXPECT_EQ(C.Get<std::string>(), MakeText(6));
}

TEST(TVariant, SelfAssignmentIsHarmless) {
    FMixed V(MakeText(7));
    const FMixed& Same = V;
    V = Same;
    EXPECT_EQ(V.Get<std::string>(), MakeText(7));
}

TEST(TVariant, VisitReturnsValue) {
    FMixed V(42);
    EXPECT_EQ(V.Visit(FDescribe()), "int:42");
    V = 1.5f;
    EXPECT_EQ(V.Visit(FDescribe()), "float");
    V = std::string("hi");
    EXPECT_EQ(V.Visit(FDescribe()), "str:hi");

    const FMixed& ConstV = V;
    EXPECT_EQ(ConstV.Visit(FDescribe()), "str:hi");
}

TEST(TVariant, VisitCanMutate) {
    auto Mutate = [](auto& Value) -> void {
        using T = std::decay_t<decltype(Value)>;
        if constexpr (std::is_same_v<T, int32>) {
            Value += 5;
        } else if constexpr (std::is_same_v<T, std::string>) {
            Value += "!";
        }
    };
    TVariant<int32, std::string> V(10);
    V.Visit(Mutate);
    EXPECT_EQ(V.Get<int32>(), 15);
    V = std::string("hey");
    V.Visit(Mutate);
    EXPECT_EQ(V.Get<std::string>(), "hey!");
}

TEST(TVariant, Equality) {
    FMixed A(5);
    FMixed B(5);
    FMixed C(6);
    FMixed D(5.0f);
    EXPECT_TRUE(A == B);
    EXPECT_FALSE(A == C);
    EXPECT_FALSE(A == D);
    EXPECT_TRUE(A != C);
    FMixed S1(MakeText(1));
    FMixed S2(MakeText(1));
    EXPECT_TRUE(S1 == S2);
}

TEST(TVariant, MoveOnlyAlternative) {
    TVariant<int32, std::unique_ptr<int32>> A(std::make_unique<int32>(5));
    ASSERT_NE(A.TryGet<std::unique_ptr<int32>>(), nullptr);
    TVariant<int32, std::unique_ptr<int32>> B(std::move(A));
    EXPECT_EQ(**B.TryGet<std::unique_ptr<int32>>(), 5);
    EXPECT_TRUE(*A.TryGet<std::unique_ptr<int32>>() == nullptr);
    B = 3;
    EXPECT_TRUE(B.IsType<int32>());
    EXPECT_EQ(B.Get<int32>(), 3);
}

TEST(TVariant, LifetimesBalanced) {
    FTracked::Alive = 0;
    {
        TVariant<FTracked, int32> V(TInPlaceType<FTracked>(), 5);
        EXPECT_EQ(FTracked::Alive, 1);
        TVariant<FTracked, int32> Copy(V);
        EXPECT_EQ(FTracked::Alive, 2);
        V.Emplace<int32>(7);
        EXPECT_EQ(FTracked::Alive, 1);
        Copy = V;
        EXPECT_EQ(FTracked::Alive, 0);
        V.Emplace<FTracked>(9);
        EXPECT_EQ(FTracked::Alive, 1);
    }
    EXPECT_EQ(FTracked::Alive, 0);
}

TEST(TVariant, AlternatingAssignmentsDoNotLeakOrCorrupt) {
    FMixed V;
    for (int32 I = 0; I < 1000; ++I) {
        if (I % 3 == 0) {
            V = I;
        } else if (I % 3 == 1) {
            V = MakeText(I);
        } else {
            V = static_cast<float>(I);
        }
    }
    EXPECT_TRUE(V.IsType<float>());
    EXPECT_EQ(V.Get<float>(), 998.0f);
}

TEST(TVariant, StorageIsAlignedForLargestAlignment) {
    using FWide = TVariant<int8, double>;
    EXPECT_GE(alignof(FWide), alignof(double));
    EXPECT_GE(sizeof(FWide), sizeof(double));
    FWide V(2.5);
    EXPECT_EQ(V.Get<double>(), 2.5);
    V = static_cast<int8>(3);
    EXPECT_EQ(V.Get<int8>(), 3);
}
