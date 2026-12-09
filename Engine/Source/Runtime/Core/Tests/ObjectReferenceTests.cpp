#include <gtest/gtest.h>

#include "HeaderToolFixture.h"
#include "Objects/ObjectReferences.h"

TEST(ObjectReferenceTests, WeakTracksIdentityAndSoftTracksPath) {
    TWeakObjectPtr<LGeneratedNode> Weak;
    TSoftObjectPtr<LGeneratedNode> Soft;
    {
        FObjectRegistry Registry;
        LObject* Parent = Registry.NewObject<LObject>(nullptr, LName("Parent"));
        auto* Node = Registry.NewObject<LGeneratedNode>(Parent, LName("Node"));
        Weak = TWeakObjectPtr<LGeneratedNode>(Node);
        Soft = TSoftObjectPtr<LGeneratedNode>(Node);
        EXPECT_EQ(Soft.Resolve(Registry), Node);
        Node->SetFlags(EObjectFlags::PendingKill);
        EXPECT_EQ(Weak.Get(), nullptr);
        EXPECT_EQ(Soft.Resolve(Registry), nullptr);
        Node->ClearFlags(EObjectFlags::PendingKill);
        ASSERT_TRUE(Registry.RenameObject(*Parent, LName("Moved")));
        EXPECT_EQ(Weak.Get(), Node);
        EXPECT_EQ(Soft.Resolve(Registry), nullptr);
        ASSERT_TRUE(Registry.DestroyObject(Parent->GetPathName()));
        EXPECT_EQ(Weak.Get(), nullptr);
        Parent = Registry.NewObject<LObject>(nullptr, LName("Parent"));
        Registry.NewObject<LObject>(Parent, LName("Node"));
        EXPECT_EQ(Soft.Resolve(Registry), nullptr);
        Registry.Clear();
        Parent = Registry.NewObject<LObject>(nullptr, LName("Parent"));
        Node = Registry.NewObject<LGeneratedNode>(Parent, LName("Node"));
        EXPECT_EQ(Soft.Resolve(Registry), Node);
        EXPECT_EQ(Weak.Get(), nullptr);
        Weak = TWeakObjectPtr<LGeneratedNode>(Node);
    }
    EXPECT_EQ(Weak.Get(), nullptr);
}

TEST(ObjectReferenceTests, InstancesCopyReflectedDefaultsWithoutSharingIdentity) {
    FReflectionRegistry Types;
    FObjectRegistry Objects;
    LClass* Type = Types.RegisterClassOf<LGeneratedNode>(LName("LocalNode"));
    ASSERT_NE(Type, nullptr);
    // Reuse the generated property descriptions on a registry-local class descriptor.
    LGeneratedNode::LSG_ReflectProperties(*Type);
    LObject* Defaults = Type->GetDefaultObject();
    ASSERT_NE(Defaults, nullptr);
    EXPECT_EQ(Type->GetDefaultObject(), Defaults);
    EXPECT_TRUE(Defaults->HasAllFlags(EObjectFlags::ClassDefaultObject | EObjectFlags::Rooted));
    const FProperty* Stats = Type->FindProperty(LName("Stats"));
    ASSERT_NE(Stats, nullptr);
    ASSERT_TRUE(Stats->ImportText(Defaults, LString("(Count=42)")));
    LObject* Instance = Type->NewInstance(Objects, nullptr, LName("Instance"));
    ASSERT_NE(Instance, nullptr);
    EXPECT_EQ(static_cast<LGeneratedNode*>(Instance)->GetCount(), 42);
    EXPECT_FALSE(Instance->HasAnyFlags(EObjectFlags::ClassDefaultObject | EObjectFlags::Rooted));
    EXPECT_FALSE(Instance->GetObjectGuid() == Defaults->GetObjectGuid());
    ASSERT_TRUE(Stats->ImportText(Defaults, LString("(Count=7)")));
    EXPECT_EQ(static_cast<LGeneratedNode*>(Instance)->GetCount(), 42);
    auto WeakDefault = TWeakObjectPtr<LObject>(Defaults);
    Types.Clear();
    EXPECT_EQ(WeakDefault.Get(), nullptr);
}
