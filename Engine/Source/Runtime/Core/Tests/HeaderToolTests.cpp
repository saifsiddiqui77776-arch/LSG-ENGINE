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
