#include <gtest/gtest.h>

#include <string>

#include "Assert.h"
#include "CoreTypes.h"
#include "Logging.h"

namespace {

std::string GLastMessage;
int GMessageCount = 0;

void CaptureSink(const FLogCategory&, ELogVerbosity, const char* Message) {
    GLastMessage = Message;
    ++GMessageCount;
}

}  // namespace

TEST(CoreTypes, PointerSizeMatchesSizeT) {
    EXPECT_EQ(sizeof(void*), sizeof(size_t));
}

TEST(CoreTypes, Uint64HoldsLargeValues) {
    const uint64 Big = 0xFFFFFFFFFFFFFFFFull;
    EXPECT_GT(Big, static_cast<uint64>(0xFFFFFFFFu));
}

TEST(Logging, SinkReceivesFormattedMessage) {
    const FLogSink Previous = SetLogSink(&CaptureSink);
    GMessageCount = 0;
    LOG(LogTemp, Warning, "value=%d name=%s", 42, "lsg");
    SetLogSink(Previous);
    EXPECT_EQ(GMessageCount, 1);
    EXPECT_EQ(GLastMessage, "value=42 name=lsg");
}

TEST(Logging, VerbosityAboveCategoryLimitIsSkipped) {
    const FLogSink Previous = SetLogSink(&CaptureSink);
    GMessageCount = 0;
    LOG(LogTemp, Verbose, "hidden");
    SetLogSink(Previous);
    EXPECT_EQ(GMessageCount, 0);
}

TEST(Assert, CheckPassesSilentlyWhenTrue) {
    check(1 + 1 == 2);
    SUCCEED();
}

TEST(Assert, EnsureReturnsConditionAndCountsFailures) {
    const uint32 Before = EnsureFailureCount();
    EXPECT_TRUE(ensure(1 + 1 == 2));
    EXPECT_EQ(EnsureFailureCount(), Before);
    EXPECT_FALSE(ensure(1 + 1 == 3));
    EXPECT_EQ(EnsureFailureCount(), Before + 1);
}

TEST(AssertDeathTest, CheckFalseAborts) {
    EXPECT_DEATH(check(1 + 1 == 3), "check failed");
}
