#include <gtest/gtest.h>

#include <thread>

#include "Objects/ObjectModification.h"
#include "Reflection/ReflectionMacros.h"

namespace {
class LModifyNode final : public LObject {
    LSG_DECLARE_CLASS(LModifyNode, LObject)
public:
    int32 Score = 17;
};
LSG_BEGIN_REFLECT(LModifyNode)
LSG_ADD_PROPERTY(Score, EPropertyFlags::EditAnywhere);
LSG_END_REFLECT()
LSG_IMPLEMENT_CLASS(LModifyNode)

class FRecorder final : public IObjectModificationHandler {
public:
    int32 Calls = 0;
    int32 OldScore = 0;
    bool bAccept = true;
    bool bTryReentry = false;
    bool bReentryResult = true;
    LObject* Last = nullptr;
    bool RecordObject(LObject& Object) override {
        ++Calls;
        Last = &Object;
        OldScore = static_cast<LModifyNode&>(Object).Score;
        if (bTryReentry) { bReentryResult = Object.Modify(); }
        return bAccept;
    }
};
}

TEST(ObjectModificationTests, RecordsPreEditValueAndAllowsCallerToRestoreIt) {
    FObjectRegistry Registry;
    auto* Node = Registry.NewObject<LModifyNode>(nullptr, LName("Node"), EObjectFlags::Transactional);
    FRecorder Recorder;
    FScopedObjectModificationHandler Scope(&Recorder);
    ASSERT_TRUE(Node->Modify());
    Node->Score = 42;
    EXPECT_EQ(Recorder.OldScore, 17);
    EXPECT_EQ(Recorder.Last, Node);
    Node->Score = Recorder.OldScore;
    EXPECT_EQ(Node->Score, 17);
    EXPECT_TRUE(Node->Modify());
    EXPECT_EQ(Recorder.Calls, 2);  // Transaction policy/deduplication belongs to the handler.
}

TEST(ObjectModificationTests, RejectsMissingHandlerNontransactionalDeadAndDefaultObjects) {
    LModifyNode Node;
    Node.SetFlags(EObjectFlags::Transactional);
    EXPECT_FALSE(Node.Modify());
    FRecorder Recorder;
    FScopedObjectModificationHandler Scope(&Recorder);
    Node.ClearFlags(EObjectFlags::Transactional);
    EXPECT_FALSE(Node.Modify());
    Node.SetFlags(EObjectFlags::Transactional | EObjectFlags::PendingKill);
    EXPECT_FALSE(Node.Modify());
    Node.ClearFlags(EObjectFlags::PendingKill);
    Node.SetFlags(EObjectFlags::ClassDefaultObject);
    EXPECT_FALSE(Node.Modify());
    EXPECT_EQ(Recorder.Calls, 0);
}

TEST(ObjectModificationTests, NestedScopesRestoreHandlersAndNullScopeSuspendsRecording) {
    LModifyNode Node;
    Node.SetFlags(EObjectFlags::Transactional);
    FRecorder Outer, Inner;
    {
        FScopedObjectModificationHandler Scope(&Outer);
        ASSERT_TRUE(Node.Modify());
        {
            FScopedObjectModificationHandler Nested(&Inner);
            ASSERT_TRUE(Node.Modify());
            { FScopedObjectModificationHandler Suspended(nullptr); EXPECT_FALSE(Node.Modify()); }
            ASSERT_TRUE(Node.Modify());
        }
        ASSERT_TRUE(Node.Modify());
    }
    EXPECT_FALSE(Node.Modify());
    EXPECT_EQ(Outer.Calls, 2);
    EXPECT_EQ(Inner.Calls, 2);
}

TEST(ObjectModificationTests, FailurePropagatesAndRecursiveRecordingIsSuppressed) {
    LModifyNode Node;
    Node.SetFlags(EObjectFlags::Transactional);
    FRecorder Recorder;
    Recorder.bAccept = false;
    Recorder.bTryReentry = true;
    FScopedObjectModificationHandler Scope(&Recorder);
    EXPECT_FALSE(Node.Modify());
    EXPECT_FALSE(Recorder.bReentryResult);
    EXPECT_EQ(Node.Score, 17);
    Recorder.bAccept = true;
    EXPECT_TRUE(Node.Modify());
    EXPECT_EQ(Recorder.Calls, 2);
}

TEST(ObjectModificationTests, ScopedHandlerDoesNotLeakToOtherThreads) {
    FRecorder Recorder;
    FScopedObjectModificationHandler Scope(&Recorder);
    bool bRecorded = true;
    std::thread Worker([&] {
        LModifyNode Local;
        Local.SetFlags(EObjectFlags::Transactional);
        bRecorded = Local.Modify();
    });
    Worker.join();
    EXPECT_FALSE(bRecorded);
    EXPECT_EQ(Recorder.Calls, 0);
}

TEST(PropertyMetadataTests, DefaultsAndVisibilityFlagsAreConsistent) {
    TValueProperty<int32> Property(LName("Score"), 0, EPropertyFlags::None);
    EXPECT_EQ(Property.GetCategory(), LString("Default"));
    EXPECT_EQ(Property.GetDisplayName(), LString("Score"));
    EXPECT_TRUE(Property.GetTooltip().IsEmpty());
    EXPECT_FALSE(Property.IsEditable());
    Property.SetFlags(EPropertyFlags::EditAnywhere);
    EXPECT_TRUE(Property.IsEditable());
    Property.SetFlags(EPropertyFlags::VisibleAnywhere);
    EXPECT_FALSE(Property.IsEditable());
    Property.SetMetaData(LName("DisplayName"), "Player score");
    Property.SetMetaData(LName("DisplayName"), "Points");
    EXPECT_EQ(Property.GetDisplayName(), LString("Points"));
    EXPECT_EQ(Property.GetAllMetaData().size(), 1u);
}

TEST(PropertyMetadataTests, ClampHintsRejectInvalidValuesWithoutChangingOutput) {
    TValueProperty<float> Property(LName("Speed"), 0, EPropertyFlags::EditAnywhere);
    double Value = 123;
    EXPECT_FALSE(Property.GetClampMin(Value));
    for (const char* Invalid : {"", "NaN", "inf", "1e999", "12junk", " 12", "12 ", "1,5"}) {
        Property.SetMetaData(LName("ClampMin"), Invalid);
        EXPECT_FALSE(Property.GetClampMin(Value)) << Invalid;
        EXPECT_EQ(Value, 123);
    }
    Property.SetMetaData(LName("ClampMin"), "-1.25e2");
    Property.SetMetaData(LName("ClampMax"), "250.5");
    ASSERT_TRUE(Property.GetClampMin(Value));
    EXPECT_EQ(Value, -125);
    ASSERT_TRUE(Property.GetClampMax(Value));
    EXPECT_EQ(Value, 250.5);
}
