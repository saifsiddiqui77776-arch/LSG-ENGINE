#include <gtest/gtest.h>
#include "HeaderToolFixture.h"

TEST(HeaderToolTests, GeneratedModuleRegistersNativeMembersAndSelfReference) {
    RegisterHeaderToolFixtureReflection();
    RegisterHeaderToolFixtureReflection();
    const LClass* Type = LGeneratedNode::StaticClass();
    EXPECT_TRUE(Type->HasFunction(LName("GetCount")));
    EXPECT_EQ(Type->NumOwnProperties(), 3);
    EXPECT_NE(FGeneratedStats::StaticStruct()->FindProperty(LName("Count")), nullptr);
    EXPECT_NE(StaticEnum<EGeneratedMode>(), nullptr);
    const auto* Next = Type->FindProperty(LName("Next"));
    ASSERT_NE(Next, nullptr);
    EXPECT_EQ(static_cast<const FObjectProperty*>(Next)->GetPropertyClass(), Type);
}

TEST(HeaderToolTests, GeneratesPropertyMetadataForDetails) {
    const auto* Property = FGeneratedStats::StaticStruct()->FindProperty(LName("Count"));
    ASSERT_NE(Property, nullptr);
    EXPECT_TRUE(Property->IsEditable());
    EXPECT_TRUE(Property->HasAnyFlags(EPropertyFlags::SaveGame));
    EXPECT_EQ(Property->GetCategory(), LString("Stats"));
    EXPECT_EQ(Property->GetDisplayName(), LString("Item count"));
    EXPECT_EQ(Property->GetTooltip(), LString("Count\nitems"));
    double Minimum = -1, Maximum = -1;
    ASSERT_TRUE(Property->GetClampMin(Minimum));
    ASSERT_TRUE(Property->GetClampMax(Maximum));
    EXPECT_EQ(Minimum, 0);
    EXPECT_EQ(Maximum, 100);
}
