#include <gtest/gtest.h>

#include "Containers/Array.h"
#include "Delegates.h"

namespace {

int StaticAdd(int A, int B) {
    return A + B;
}

int GStaticCalls = 0;
void StaticCounter() {
    ++GStaticCalls;
}

struct FCounter {
    int Total = 0;
    void Add(int Value) { Total += Value; }
    int Twice(int Value) const { return Value * 2; }
    int Scale(int Value) { return Value * Factor; }
    int Factor = 3;
};

DECLARE_DELEGATE_OneParam(FOnValue, int);
DECLARE_DELEGATE_RetVal_OneParam(int, FGetDouble, int);
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnPair, int, int);
DECLARE_MULTICAST_DELEGATE(FOnPing);

}  // namespace

TEST(Delegate, UnboundByDefault) {
    TDelegate<void()> D;
    EXPECT_FALSE(D.IsBound());
    EXPECT_FALSE(D.ExecuteIfBound());
}

TEST(Delegate, BindLambdaReturnsValue) {
    TDelegate<int(int)> D;
    D.BindLambda([](int X) { return X * 10; });
    EXPECT_TRUE(D.IsBound());
    EXPECT_EQ(D.Execute(4), 40);
}

TEST(Delegate, LambdaCapturesState) {
    int Hits = 0;
    TDelegate<void(int)> D;
    D.BindLambda([&Hits](int N) { Hits += N; });
    D.Execute(2);
    D.Execute(5);
    EXPECT_EQ(Hits, 7);
}

TEST(Delegate, BindStatic) {
    TDelegate<int(int, int)> D;
    D.BindStatic(&StaticAdd);
    EXPECT_EQ(D.Execute(2, 3), 5);
}

TEST(Delegate, BindRawMemberAndConstMember) {
    FCounter Counter;
    TDelegate<void(int)> Add;
    Add.BindRaw(&Counter, &FCounter::Add);
    Add.Execute(4);
    Add.Execute(6);
    EXPECT_EQ(Counter.Total, 10);

    const FCounter& ConstRef = Counter;
    TDelegate<int(int)> Twice;
    Twice.BindRaw(&ConstRef, &FCounter::Twice);
    EXPECT_EQ(Twice.Execute(21), 42);
}

TEST(Delegate, ExecuteIfBoundReturnsWhetherCalled) {
    int Hits = 0;
    TDelegate<void()> D;
    EXPECT_FALSE(D.ExecuteIfBound());
    D.BindLambda([&Hits]() { ++Hits; });
    EXPECT_TRUE(D.ExecuteIfBound());
    EXPECT_EQ(Hits, 1);
}

TEST(Delegate, UnbindAndRebind) {
    TDelegate<int()> D;
    D.BindLambda([]() { return 1; });
    D.Unbind();
    EXPECT_FALSE(D.IsBound());
    D.BindLambda([]() { return 2; });
    D.BindLambda([]() { return 3; });
    EXPECT_EQ(D.Execute(), 3);
}

TEST(Delegate, CopyKeepsBinding) {
    int Hits = 0;
    TDelegate<void()> A;
    A.BindLambda([&Hits]() { ++Hits; });
    TDelegate<void()> B = A;
    A.Execute();
    B.Execute();
    EXPECT_EQ(Hits, 2);
}

TEST(Delegate, ReferenceParameterIsPassedThrough) {
    TDelegate<void(int&)> D;
    D.BindLambda([](int& Value) { Value += 100; });
    int X = 1;
    D.Execute(X);
    EXPECT_EQ(X, 101);
}

TEST(Delegate, BindSPLiveObject) {
    TSharedPtr<FCounter> Counter = MakeShared<FCounter>();
    TDelegate<int(int)> D;
    D.BindSP(Counter, &FCounter::Scale);
    EXPECT_EQ(D.Execute(5), 15);
}

TEST(Delegate, BindSPExpiredObjectDoesNothing) {
    TSharedPtr<FCounter> Counter = MakeShared<FCounter>();
    TDelegate<int(int)> Scale;
    TDelegate<void(int)> Add;
    Scale.BindSP(Counter, &FCounter::Scale);
    Add.BindSP(Counter, &FCounter::Add);
    Counter.reset();
    EXPECT_TRUE(Scale.IsBound());
    EXPECT_EQ(Scale.Execute(5), 0);
    EXPECT_TRUE(Add.ExecuteIfBound(1));
}

TEST(Delegate, DeclareMacrosCompileAndWork) {
    int Seen = 0;
    FOnValue OnValue;
    OnValue.BindLambda([&Seen](int V) { Seen = V; });
    OnValue.Execute(9);
    EXPECT_EQ(Seen, 9);

    FGetDouble GetDouble;
    GetDouble.BindLambda([](int V) { return V * 2; });
    EXPECT_EQ(GetDouble.Execute(8), 16);
}

TEST(DelegateHandle, DefaultInvalidAndGeneratedUnique) {
    FDelegateHandle None;
    EXPECT_FALSE(None.IsValid());
    FDelegateHandle A = FDelegateHandle::Generate();
    FDelegateHandle B = FDelegateHandle::Generate();
    EXPECT_TRUE(A.IsValid());
    EXPECT_NE(A, B);
    A.Reset();
    EXPECT_FALSE(A.IsValid());
}

TEST(Multicast, EmptyBroadcastIsFine) {
    FOnPing Ping;
    EXPECT_FALSE(Ping.IsBound());
    Ping.Broadcast();
    EXPECT_EQ(Ping.GetNumBound(), 0);
}

TEST(Multicast, CallsListenersInAddOrder) {
    TArray<int> Order;
    FOnPing Ping;
    Ping.AddLambda([&Order]() { Order.Add(1); });
    Ping.AddLambda([&Order]() { Order.Add(2); });
    Ping.AddLambda([&Order]() { Order.Add(3); });
    Ping.Broadcast();
    ASSERT_EQ(Order.Num(), 3);
    EXPECT_EQ(Order[0], 1);
    EXPECT_EQ(Order[1], 2);
    EXPECT_EQ(Order[2], 3);
    EXPECT_EQ(Ping.GetNumBound(), 3);
}

TEST(Multicast, PassesArguments) {
    int Sum = 0;
    FOnPair Pair;
    Pair.AddLambda([&Sum](int A, int B) { Sum += A * B; });
    Pair.AddLambda([&Sum](int A, int B) { Sum += A + B; });
    Pair.Broadcast(3, 4);
    EXPECT_EQ(Sum, 12 + 7);
}

TEST(Multicast, AddStaticAndAddRaw) {
    GStaticCalls = 0;
    FCounter Counter;
    FOnPing Ping;
    TMulticastDelegate<void(int)> Value;
    Ping.AddStatic(&StaticCounter);
    Value.AddRaw(&Counter, &FCounter::Add);
    Ping.Broadcast();
    Value.Broadcast(5);
    Value.Broadcast(6);
    EXPECT_EQ(GStaticCalls, 1);
    EXPECT_EQ(Counter.Total, 11);
}

TEST(Multicast, RemoveByHandle) {
    int A = 0;
    int B = 0;
    FOnPing Ping;
    FDelegateHandle HandleA = Ping.AddLambda([&A]() { ++A; });
    Ping.AddLambda([&B]() { ++B; });
    EXPECT_TRUE(Ping.Remove(HandleA));
    EXPECT_FALSE(Ping.Remove(HandleA));
    EXPECT_FALSE(Ping.Remove(FDelegateHandle()));
    Ping.Broadcast();
    EXPECT_EQ(A, 0);
    EXPECT_EQ(B, 1);
    EXPECT_EQ(Ping.GetNumBound(), 1);
}

TEST(Multicast, RemoveAllByOwner) {
    FCounter One;
    FCounter Two;
    TMulticastDelegate<void(int)> Value;
    Value.AddRaw(&One, &FCounter::Add);
    Value.AddRaw(&One, &FCounter::Add);
    Value.AddRaw(&Two, &FCounter::Add);
    EXPECT_EQ(Value.RemoveAll(&One), 2);
    EXPECT_EQ(Value.RemoveAll(&One), 0);
    EXPECT_EQ(Value.RemoveAll(nullptr), 0);
    Value.Broadcast(7);
    EXPECT_EQ(One.Total, 0);
    EXPECT_EQ(Two.Total, 7);
}

TEST(Multicast, AddSPSkipsExpiredObjects) {
    TSharedPtr<FCounter> Alive = MakeShared<FCounter>();
    TSharedPtr<FCounter> Gone = MakeShared<FCounter>();
    TMulticastDelegate<void(int)> Value;
    Value.AddSP(Alive, &FCounter::Add);
    Value.AddSP(Gone, &FCounter::Add);
    Gone.reset();
    Value.Broadcast(4);
    EXPECT_EQ(Alive->Total, 4);
    EXPECT_EQ(Value.RemoveAll(Alive.get()), 1);
}

TEST(Multicast, ClearRemovesEverything) {
    int Hits = 0;
    FOnPing Ping;
    Ping.AddLambda([&Hits]() { ++Hits; });
    Ping.AddLambda([&Hits]() { ++Hits; });
    Ping.Clear();
    EXPECT_FALSE(Ping.IsBound());
    Ping.Broadcast();
    EXPECT_EQ(Hits, 0);
}

TEST(Multicast, ListenerCanRemoveItselfDuringBroadcast) {
    int Hits = 0;
    FOnPing Ping;
    FDelegateHandle Self;
    Self = Ping.AddLambda([&]() {
        ++Hits;
        Ping.Remove(Self);
    });
    Ping.Broadcast();
    Ping.Broadcast();
    EXPECT_EQ(Hits, 1);
    EXPECT_FALSE(Ping.IsBound());
}

TEST(Multicast, RemovingLaterListenerDuringBroadcastSkipsIt) {
    int FirstHits = 0;
    int SecondHits = 0;
    FOnPing Ping;
    FDelegateHandle Second;
    Ping.AddLambda([&]() {
        ++FirstHits;
        Ping.Remove(Second);
    });
    Second = Ping.AddLambda([&SecondHits]() { ++SecondHits; });
    Ping.Broadcast();
    EXPECT_EQ(FirstHits, 1);
    EXPECT_EQ(SecondHits, 0);
}

TEST(Multicast, ListenerAddedDuringBroadcastRunsNextTime) {
    int LateHits = 0;
    bool bAdded = false;
    FOnPing Ping;
    Ping.AddLambda([&]() {
        if (!bAdded) {
            bAdded = true;
            Ping.AddLambda([&LateHits]() { ++LateHits; });
        }
    });
    Ping.Broadcast();
    EXPECT_EQ(LateHits, 0);
    EXPECT_EQ(Ping.GetNumBound(), 2);
    Ping.Broadcast();
    EXPECT_EQ(LateHits, 1);
}

TEST(Multicast, ManyAddsDuringBroadcastAreSafe) {
    int Hits = 0;
    FOnPing Ping;
    Ping.AddLambda([&]() {
        for (int32 I = 0; I < 200; ++I) {
            Ping.AddLambda([&Hits]() { ++Hits; });
        }
    });
    Ping.Broadcast();
    EXPECT_EQ(Hits, 0);
    EXPECT_EQ(Ping.GetNumBound(), 201);
}

TEST(Multicast, ClearDuringBroadcastStopsRemaining) {
    int Hits = 0;
    FOnPing Ping;
    Ping.AddLambda([&]() {
        ++Hits;
        Ping.Clear();
    });
    Ping.AddLambda([&Hits]() { Hits += 100; });
    Ping.Broadcast();
    EXPECT_EQ(Hits, 1);
    EXPECT_FALSE(Ping.IsBound());
}

TEST(Multicast, NestedBroadcastWorks) {
    int Depth = 0;
    int Max = 0;
    int Inner = 0;
    FOnPing Ping;
    Ping.AddLambda([&]() {
        ++Depth;
        Max = Depth > Max ? Depth : Max;
        if (Depth < 3) {
            Ping.Broadcast();
        }
        --Depth;
    });
    Ping.AddLambda([&Inner]() { ++Inner; });
    Ping.Broadcast();
    EXPECT_EQ(Max, 3);
    EXPECT_EQ(Inner, 3);
}

TEST(Multicast, MoveKeepsListeners) {
    int Hits = 0;
    FOnPing A;
    A.AddLambda([&Hits]() { ++Hits; });
    FOnPing B = std::move(A);
    B.Broadcast();
    EXPECT_EQ(Hits, 1);
    EXPECT_EQ(B.GetNumBound(), 1);
}

TEST(Multicast, ManyListenersAddRemoveStress) {
    int Hits = 0;
    FOnPing Ping;
    TArray<FDelegateHandle> Handles;
    for (int32 I = 0; I < 1000; ++I) {
        Handles.Add(Ping.AddLambda([&Hits]() { ++Hits; }));
    }
    for (int32 I = 0; I < 1000; I += 2) {
        EXPECT_TRUE(Ping.Remove(Handles[I]));
    }
    EXPECT_EQ(Ping.GetNumBound(), 500);
    Ping.Broadcast();
    EXPECT_EQ(Hits, 500);
}
