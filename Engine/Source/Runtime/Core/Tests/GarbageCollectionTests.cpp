#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "Objects/ObjectReferences.h"
#include "Reflection/ReflectionMacros.h"

namespace {

struct FCollectionLinks {
    LSG_DECLARE_STRUCT(FCollectionLinks)
    TArray<LObject*> Targets;
};

LSG_BEGIN_REFLECT_STRUCT(FCollectionLinks)
LSG_ADD_PROPERTY(Targets, EPropertyFlags::None);
LSG_END_REFLECT_STRUCT()
LSG_IMPLEMENT_STRUCT(FCollectionLinks)

class LCollectionBase : public LObject {
    LSG_DECLARE_CLASS(LCollectionBase, LObject)
public:
    LObject* Next = nullptr;
};

LSG_BEGIN_REFLECT(LCollectionBase)
LSG_ADD_PROPERTY(Next, EPropertyFlags::None);
LSG_END_REFLECT()
LSG_IMPLEMENT_CLASS(LCollectionBase)

class LCollectionNode final : public LCollectionBase {
    LSG_DECLARE_CLASS(LCollectionNode, LCollectionBase)
public:
    ~LCollectionNode() override {
        if (DestroyedPaths) {
            DestroyedPaths->push_back(std::string(*GetPathName()));
        }
    }

    TArray<FCollectionLinks> Groups;
    // These non-owning references are deliberately not strong reflected properties.
    TWeakObjectPtr<LObject> Weak;
    TSoftObjectPtr<LObject> Soft;
    std::vector<std::string>* DestroyedPaths = nullptr;
};

LSG_BEGIN_REFLECT(LCollectionNode)
LSG_ADD_PROPERTY(Groups, EPropertyFlags::Transient);
LSG_END_REFLECT()
LSG_IMPLEMENT_CLASS(LCollectionNode)

bool FinishCollection(FObjectRegistry& Registry, std::size_t Budget = 1) {
    // A bound makes a broken collector fail the test rather than hang the runner.
    for (std::size_t Step = 0; Step < 100000; ++Step) {
        if (Registry.CollectGarbageStep(Budget)) {
            return true;
        }
    }
    return false;
}

}  // namespace

TEST(GarbageCollectionTests, EmptyRegistryAndZeroBudgetDoNoObjectWork) {
    FObjectRegistry Registry;
    EXPECT_TRUE(Registry.CollectGarbageStep(0));
    auto* Object = Registry.NewObject<LObject>(nullptr, LName("Garbage"));
    TWeakObjectPtr Weak(Object);
    for (int32 Step = 0; Step < 3; ++Step) {
        EXPECT_FALSE(Registry.CollectGarbageStep(0));
        EXPECT_EQ(Weak.Get(), Object);
        EXPECT_EQ(Registry.Num(), 1u);
    }
    ASSERT_TRUE(FinishCollection(Registry));
    EXPECT_EQ(Weak.Get(), nullptr);
    EXPECT_EQ(Registry.Num(), 0u);
    EXPECT_TRUE(Registry.CollectGarbageStep(1));
}

TEST(GarbageCollectionTests, SweepRespectsTheRemainingObjectBudget) {
    FObjectRegistry Registry;
    for (int32 Index = 0; Index < 5; ++Index) {
        Registry.NewObject<LObject>(nullptr, LName(LString::Printf("Garbage%d", Index)));
    }
    // Scanning roots consumes this call's entire budget, before any sweep can run.
    EXPECT_FALSE(Registry.CollectGarbageStep(5));
    EXPECT_EQ(Registry.Num(), 5u);
    EXPECT_FALSE(Registry.CollectGarbageStep(0));
    EXPECT_EQ(Registry.Num(), 5u);
    EXPECT_FALSE(Registry.CollectGarbageStep(1));
    EXPECT_EQ(Registry.Num(), 4u);
    EXPECT_FALSE(Registry.CollectGarbageStep(2));
    EXPECT_EQ(Registry.Num(), 2u);
    EXPECT_TRUE(Registry.CollectGarbageStep(2));
    EXPECT_EQ(Registry.Num(), 0u);
}

TEST(GarbageCollectionTests, RetainsReachableCyclesAndReclaimsUnreachableCycles) {
    FObjectRegistry Registry;
    auto* Root = Registry.NewObject<LCollectionNode>(nullptr, LName("Root"), EObjectFlags::Rooted);
    auto* First = Registry.NewObject<LCollectionNode>(nullptr, LName("First"));
    auto* Second = Registry.NewObject<LCollectionNode>(nullptr, LName("Second"));
    Root->Next = First;
    First->Next = Second;
    Second->Next = First;
    auto* LostFirst = Registry.NewObject<LCollectionNode>(nullptr, LName("LostFirst"));
    auto* LostSecond = Registry.NewObject<LCollectionNode>(nullptr, LName("LostSecond"));
    LostFirst->Next = LostSecond;
    LostSecond->Next = LostFirst;
    auto* Self = Registry.NewObject<LCollectionNode>(nullptr, LName("Self"));
    Self->Next = Self;
    TWeakObjectPtr LostWeak(LostFirst);
    TWeakObjectPtr SelfWeak(Self);
    TWeakObjectPtr FirstWeak(First);

    ASSERT_TRUE(FinishCollection(Registry));
    EXPECT_EQ(Registry.Num(), 3u);
    EXPECT_EQ(FirstWeak.Get(), First);
    EXPECT_EQ(LostWeak.Get(), nullptr);
    EXPECT_EQ(SelfWeak.Get(), nullptr);
    ASSERT_TRUE(FinishCollection(Registry, 64));
    EXPECT_EQ(Registry.Num(), 3u);

    Registry.CancelGarbageCollection();
    Root->ClearFlags(EObjectFlags::Rooted);
    ASSERT_TRUE(FinishCollection(Registry));
    EXPECT_EQ(Registry.Num(), 0u);
    EXPECT_EQ(FirstWeak.Get(), nullptr);
}

TEST(GarbageCollectionTests, TracesInheritedLinksAndArraysOfStructsIncludingTransientFields) {
    FObjectRegistry Registry;
    auto* Root = Registry.NewObject<LCollectionNode>(nullptr, LName("Root"), EObjectFlags::Rooted);
    auto* Direct = Registry.NewObject<LCollectionNode>(nullptr, LName("Direct"));
    auto* Nested = Registry.NewObject<LCollectionNode>(nullptr, LName("Nested"));
    auto* Transitive = Registry.NewObject<LCollectionNode>(nullptr, LName("Transitive"));
    Root->Next = Direct;
    auto& Links = Root->Groups.Emplace();
    Links.Targets.Add(nullptr);
    Links.Targets.Add(Nested);
    Links.Targets.Add(Nested);
    Links.Targets.Add(Root);
    Nested->Next = Transitive;
    Registry.NewObject<LObject>(nullptr, LName("Unreachable"));

    ASSERT_TRUE(FinishCollection(Registry));
    EXPECT_EQ(Registry.Num(), 4u);
    EXPECT_EQ(Registry.FindObject(LString("Direct")), Direct);
    EXPECT_EQ(Registry.FindObject(LString("Nested")), Nested);
    EXPECT_EQ(Registry.FindObject(LString("Transitive")), Transitive);
}

TEST(GarbageCollectionTests, WeakSoftAndNonRootFlagsDoNotRetainTargets) {
    FObjectRegistry Registry;
    auto* Root = Registry.NewObject<LCollectionNode>(nullptr, LName("Root"), EObjectFlags::Rooted);
    auto* Target = Registry.NewObject<LObject>(nullptr, LName("Target"),
        EObjectFlags::Public | EObjectFlags::Standalone | EObjectFlags::Transient | EObjectFlags::Transactional);
    Root->Weak = TWeakObjectPtr<LObject>(Target);
    Root->Soft = TSoftObjectPtr<LObject>(Target);

    ASSERT_TRUE(FinishCollection(Registry));
    EXPECT_EQ(Registry.Num(), 1u);
    EXPECT_EQ(Root->Weak.Get(), nullptr);
    EXPECT_EQ(Root->Soft.Resolve(Registry), nullptr);
}

TEST(GarbageCollectionTests, RootedChildRetainsItsOuterChainButNotItsSiblings) {
    FObjectRegistry Registry;
    auto* Package = Registry.NewObject<LPackage>(nullptr, LName("Package"));
    auto* Parent = Registry.NewObject<LCollectionNode>(Package, LName("Parent"));
    auto* Child = Registry.NewObject<LCollectionNode>(Parent, LName("Child"), EObjectFlags::Rooted);
    auto* Sibling = Registry.NewObject<LCollectionNode>(Parent, LName("Sibling"));
    TWeakObjectPtr SiblingWeak(Sibling);
    ASSERT_TRUE(FinishCollection(Registry));
    EXPECT_EQ(Registry.Num(), 3u);
    EXPECT_EQ(SiblingWeak.Get(), nullptr);
    EXPECT_EQ(Child->GetPathName(), LString("Package.Parent.Child"));
    EXPECT_EQ(Registry.FindObject(LString("Package")), Package);
    EXPECT_EQ(Registry.FindObject(LString("Package.Parent")), Parent);

    Registry.CancelGarbageCollection();
    Child->ClearFlags(EObjectFlags::Rooted);
    ASSERT_TRUE(FinishCollection(Registry));
    EXPECT_EQ(Registry.Num(), 0u);
}

TEST(GarbageCollectionTests, DoesNotTraceForeignObjectsOrTheirLinksBackIntoTheRegistry) {
    FObjectRegistry OtherRegistry;
    auto* Foreign = OtherRegistry.NewObject<LCollectionNode>(nullptr, LName("Foreign"));
    FObjectRegistry Registry;
    auto* Root = Registry.NewObject<LCollectionNode>(nullptr, LName("Root"), EObjectFlags::Rooted);
    auto* Target = Registry.NewObject<LObject>(nullptr, LName("Target"));
    Root->Next = Foreign;
    Foreign->Next = Target;
    TWeakObjectPtr TargetWeak(Target);

    ASSERT_TRUE(FinishCollection(Registry));
    EXPECT_EQ(Registry.Num(), 1u);
    EXPECT_EQ(TargetWeak.Get(), nullptr);
    EXPECT_EQ(OtherRegistry.Num(), 1u);
    EXPECT_EQ(OtherRegistry.FindObject(LString("Foreign")), Foreign);
    Foreign->Next = nullptr;
}

TEST(GarbageCollectionTests, DestroysChildrenBeforeOutersAcrossSweepStepsAndExplicitRemoval) {
    for (int32 Mode = 0; Mode < 4; ++Mode) {
        SCOPED_TRACE(Mode);
        std::vector<std::string> Destroyed;
        {
            FObjectRegistry Registry;
            auto* Parent = Registry.NewObject<LCollectionNode>(nullptr, LName("Parent"));
            auto* Child = Registry.NewObject<LCollectionNode>(Parent, LName("Child"));
            auto* Grandchild = Registry.NewObject<LCollectionNode>(Child, LName("Grandchild"));
            Parent->DestroyedPaths = &Destroyed;
            Child->DestroyedPaths = &Destroyed;
            Grandchild->DestroyedPaths = &Destroyed;
            if (Mode == 0) {
                ASSERT_TRUE(FinishCollection(Registry));
            } else if (Mode == 1) {
                ASSERT_TRUE(Registry.DestroyObject(LString("Parent")));
            } else if (Mode == 2) {
                Registry.Clear();
            }
            // Mode 3 verifies registry destruction itself.
        }
        EXPECT_EQ(Destroyed, (std::vector<std::string>{
            "Parent.Child.Grandchild", "Parent.Child", "Parent"}));
    }
}

TEST(GarbageCollectionTests, CancelAllowsRootAndLinkChangesAfterMarking) {
    FObjectRegistry Registry;
    auto* Root = Registry.NewObject<LCollectionNode>(nullptr, LName("Root"), EObjectFlags::Rooted);
    auto* Target = Registry.NewObject<LObject>(nullptr, LName("Target"));
    EXPECT_FALSE(Registry.CollectGarbageStep(3));  // Root scan and root trace, no sweep budget.
    Registry.CancelGarbageCollection();
    Root->Next = Target;
    ASSERT_TRUE(FinishCollection(Registry));
    EXPECT_EQ(Registry.Num(), 2u);
    EXPECT_EQ(Registry.FindObject(LString("Target")), Target);

    EXPECT_FALSE(Registry.CollectGarbageStep(1));
    Registry.CancelGarbageCollection();
    Root->Next = nullptr;
    Root->ClearFlags(EObjectFlags::Rooted);
    Target->SetFlags(EObjectFlags::Rooted);
    ASSERT_TRUE(FinishCollection(Registry));
    EXPECT_EQ(Registry.Num(), 1u);
    EXPECT_EQ(Registry.FindObject(LString("Target")), Target);
}

TEST(GarbageCollectionTests, CreatingObjectsRestartsAPartialScanOrSweep) {
    for (std::size_t InitialBudget : {1u, 3u}) {
        SCOPED_TRACE(InitialBudget);
        FObjectRegistry Registry;
        auto* Target = Registry.NewObject<LObject>(nullptr, LName("ATarget"));
        Registry.NewObject<LObject>(nullptr, LName("ZGarbage"));
        EXPECT_FALSE(Registry.CollectGarbageStep(InitialBudget));
        auto* Root = Registry.NewObject<LCollectionNode>(nullptr, LName("Root"), EObjectFlags::Rooted);
        Root->Next = Target;
        ASSERT_TRUE(FinishCollection(Registry));
        EXPECT_EQ(Registry.Num(), 2u);
        EXPECT_EQ(Registry.FindObject(LString("ATarget")), Target);
        EXPECT_EQ(Registry.FindObject(LString("ZGarbage")), nullptr);
    }
}

TEST(GarbageCollectionTests, RenameDestroyAndClearDiscardPendingMarkWork) {
    FObjectRegistry Registry;
    auto* Parent = Registry.NewObject<LCollectionNode>(nullptr, LName("Parent"));
    auto* Child = Registry.NewObject<LCollectionNode>(Parent, LName("Child"), EObjectFlags::Rooted);
    EXPECT_FALSE(Registry.CollectGarbageStep(2));
    ASSERT_TRUE(Registry.RenameObject(*Parent, LName("Moved")));
    ASSERT_TRUE(FinishCollection(Registry));
    EXPECT_EQ(Registry.FindObject(LString("Moved.Child")), Child);
    EXPECT_EQ(Registry.FindObject(LString("Parent.Child")), nullptr);

    auto* Survivor = Registry.NewObject<LObject>(nullptr, LName("Survivor"), EObjectFlags::Rooted);
    EXPECT_FALSE(Registry.CollectGarbageStep(Registry.Num()));
    ASSERT_TRUE(Registry.DestroyObject(LString("Moved")));
    ASSERT_TRUE(FinishCollection(Registry));
    EXPECT_EQ(Registry.Num(), 1u);
    EXPECT_EQ(Registry.FindObject(LString("Survivor")), Survivor);

    EXPECT_FALSE(Registry.CollectGarbageStep(1));
    Registry.Clear();
    EXPECT_TRUE(Registry.CollectGarbageStep(1));
    auto* Fresh = Registry.NewObject<LObject>(nullptr, LName("Fresh"), EObjectFlags::Rooted);
    ASSERT_TRUE(FinishCollection(Registry));
    EXPECT_EQ(Registry.Num(), 1u);
    EXPECT_EQ(Registry.FindObject(LString("Fresh")), Fresh);
}

TEST(GarbageCollectionTests, LongReferenceChainUsesAnIterativeMarkStack) {
    FObjectRegistry Registry;
    auto* Root = Registry.NewObject<LCollectionNode>(nullptr, LName("Root"), EObjectFlags::Rooted);
    LCollectionNode* Tail = Root;
    for (int32 Index = 0; Index < 4096; ++Index) {
        auto* Node = Registry.NewObject<LCollectionNode>(nullptr, LName(LString::Printf("Node%d", Index)));
        Tail->Next = Node;
        Tail = Node;
    }
    Tail->Next = Root;
    ASSERT_TRUE(FinishCollection(Registry, 7));
    EXPECT_EQ(Registry.Num(), 4097u);

    Registry.CancelGarbageCollection();
    Root->ClearFlags(EObjectFlags::Rooted);
    ASSERT_TRUE(FinishCollection(Registry, 7));
    EXPECT_EQ(Registry.Num(), 0u);
}
