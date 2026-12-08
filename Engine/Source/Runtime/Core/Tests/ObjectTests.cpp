#include <gtest/gtest.h>

#include "Objects/Object.h"

namespace {
class FTestObject final : public LObject {
public:
    explicit FTestObject(int32 InValue = 0) : Value(InValue) {}
    int32 Value;
};
}  // namespace

TEST(LObject, RegistryCreatesAndFindsObjectsByPath) {
    FObjectRegistry Registry;
    LPackage* Package = Registry.NewObject<LPackage>(nullptr, LName("Game"));
    FTestObject* Actor = Registry.NewObject<FTestObject>(Package, LName("Actor"), 42);
    ASSERT_NE(Package, nullptr);
    ASSERT_NE(Actor, nullptr);
    EXPECT_EQ(Actor->GetOuter(), Package);
    EXPECT_EQ(Actor->GetPathName(), LString("Game.Actor"));
    EXPECT_EQ(Registry.FindObject(LString("Game.Actor")), Actor);
    EXPECT_EQ(Actor->Value, 42);
}

TEST(LObject, DuplicateSiblingNamesAreMadeUnique) {
    FObjectRegistry Registry;
    LPackage* Package = Registry.NewObject<LPackage>(nullptr, LName("Game"));
    LObject* First = Registry.NewObject<LObject>(Package, LName("Item"));
    LObject* Second = Registry.NewObject<LObject>(Package, LName("Item"));
    EXPECT_NE(First, Second);
    EXPECT_EQ(First->GetPathName(), LString("Game.Item"));
    EXPECT_NE(Second->GetPathName(), First->GetPathName());
    EXPECT_EQ(Registry.FindObject(Second->GetPathName()), Second);
}

TEST(LObject, FlagsCanBeSetAndCleared) {
    FObjectRegistry Registry;
    LObject* Object = Registry.NewObject<LObject>(nullptr, LName("Flagged"),
                                                   EObjectFlags::Public | EObjectFlags::Transient);
    EXPECT_TRUE(Object->HasAnyFlags(EObjectFlags::Public));
    EXPECT_TRUE(Object->HasAllFlags(EObjectFlags::Public | EObjectFlags::Transient));
    Object->ClearFlags(EObjectFlags::Transient);
    EXPECT_FALSE(Object->HasAnyFlags(EObjectFlags::Transient));
    Object->SetFlags(EObjectFlags::Rooted);
    EXPECT_TRUE(Object->HasAnyFlags(EObjectFlags::Rooted));
}

TEST(LObject, RenameUpdatesObjectAndDescendantPaths) {
    FObjectRegistry Registry;
    LPackage* Package = Registry.NewObject<LPackage>(nullptr, LName("Before"));
    LObject* Child = Registry.NewObject<LObject>(Package, LName("Child"));
    ASSERT_TRUE(Registry.RenameObject(*Package, LName("After")));
    EXPECT_EQ(Package->GetPathName(), LString("After"));
    EXPECT_EQ(Child->GetPathName(), LString("After.Child"));
    EXPECT_EQ(Registry.FindObject(LString("After.Child")), Child);
    EXPECT_EQ(Registry.FindObject(LString("Before.Child")), nullptr);
}

TEST(LObject, RenameRejectsCollisionAndNone) {
    FObjectRegistry Registry;
    LObject* A = Registry.NewObject<LObject>(nullptr, LName("A"));
    Registry.NewObject<LObject>(nullptr, LName("B"));
    EXPECT_FALSE(Registry.RenameObject(*A, LName("B")));
    EXPECT_FALSE(Registry.RenameObject(*A, LName()));
    EXPECT_EQ(A->GetPathName(), LString("A"));
}

TEST(LObject, DestroyRemovesObjectAndItsDescendants) {
    FObjectRegistry Registry;
    LPackage* Package = Registry.NewObject<LPackage>(nullptr, LName("Game"));
    Registry.NewObject<LObject>(Package, LName("Child"));
    EXPECT_EQ(Registry.Num(), 2u);
    EXPECT_TRUE(Registry.DestroyObject(LString("Game")));
    EXPECT_EQ(Registry.Num(), 0u);
    EXPECT_EQ(Registry.FindObject(LString("Game.Child")), nullptr);
    EXPECT_FALSE(Registry.DestroyObject(LString("Game")));
}
