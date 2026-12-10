#include <gtest/gtest.h>

#include <limits>

#include "DeviceInput.h"
#include "PlatformText.h"

namespace {
FDeviceEvent Key(int Device, int Code, float Value, EInputKind Kind = EInputKind::Key) {
    FDeviceEvent E;
    E.Kind = Kind;
    E.Device = Device;
    E.Code = Code;
    E.Value = Value;
    return E;
}
FInputContext Movement() {
    return {"Game",
            0,
            true,
            {{"Move", EInputKind::Key, 1, -1, 0},
             {"Move", EInputKind::Key, 2, 1, 0},
             {"Stick", EInputKind::Axis, 0, 1, 0.2f}}};
}
}  // namespace
TEST(DeviceInputTests, OpposingKeysAndRepeatProduceCorrectEdges) {
    FInputMapper M;
    M.SetContexts({Movement()});
    auto R = M.Process(Key(1, 2, 1));
    ASSERT_EQ(R.size(), 1u);
    EXPECT_TRUE(R[0].bPressed);
    EXPECT_TRUE(M.Process(Key(1, 2, 1)).empty());
    R = M.Process(Key(1, 1, 1));
    ASSERT_EQ(R.size(), 1u);
    EXPECT_TRUE(R[0].bReleased);
    EXPECT_FLOAT_EQ(M.Value("Move"), 0);
    M.Process(Key(1, 1, 0));
    EXPECT_FLOAT_EQ(M.Value("Move"), 1);
    R = M.Process(Key(1, 2, 0));
    ASSERT_EQ(R.size(), 1u);
    EXPECT_TRUE(R[0].bReleased);
}
TEST(DeviceInputTests, PriorityConsumesOnlyMatchingBindings) {
    FInputMapper M;
    M.SetContexts({Movement(), {"UI", 10, true, {{"UI", EInputKind::Key, 2, 1, 0}}}});
    M.Process(Key(1, 2, 1));
    EXPECT_FLOAT_EQ(M.Value("UI"), 1);
    EXPECT_FLOAT_EQ(M.Value("Move"), 0);
    M.Process(Key(1, 1, 1));
    EXPECT_FLOAT_EQ(M.Value("Move"), -1);
}
TEST(DeviceInputTests, NonConsumingContextsShareInput) {
    FInputMapper M;
    M.SetContexts({Movement(), {"UI", 10, false, {{"UI", EInputKind::Key, 2, 1, 0}}}});
    EXPECT_EQ(M.Process(Key(1, 2, 1)).size(), 2u);
    EXPECT_FLOAT_EQ(M.Value("Move"), 1);
}
TEST(DeviceInputTests, DeadZoneRescalesAndRejectsNonFiniteValues) {
    FInputMapper M;
    M.SetContexts({Movement()});
    EXPECT_TRUE(M.Process(Key(1, 0, 0.1f, EInputKind::Axis)).empty());
    M.Process(Key(1, 0, 0.6f, EInputKind::Axis));
    EXPECT_NEAR(M.Value("Stick"), 0.5f, 1e-6f);
    EXPECT_TRUE(
        M.Process(Key(1, 0, std::numeric_limits<float>::quiet_NaN(), EInputKind::Axis)).empty());
    EXPECT_NEAR(M.Value("Stick"), 0.5f, 1e-6f);
    M.Process(Key(1, 0, -2, EInputKind::Axis));
    EXPECT_FLOAT_EQ(M.Value("Stick"), -1);
}
TEST(DeviceInputTests, DisconnectReleasesOnlyThatDeviceAndFocusReleasesAll) {
    FInputMapper M;
    M.SetContexts({Movement()});
    M.Process(Key(1, 2, 1));
    M.Process(Key(2, 2, 1));
    EXPECT_TRUE(M.Cancel(1).empty());
    EXPECT_FLOAT_EQ(M.Value("Move"), 1);
    auto R = M.Cancel();
    ASSERT_EQ(R.size(), 1u);
    EXPECT_TRUE(R[0].bReleased);
    EXPECT_TRUE(M.Cancel().empty());
}
TEST(DeviceInputTests, ContextReplacementClearsHeldState) {
    FInputMapper M;
    M.SetContexts({Movement()});
    M.Process(Key(1, 2, 1));
    M.Cancel();
    M.SetContexts({Movement()});
    EXPECT_FLOAT_EQ(M.Value("Move"), 0);
    EXPECT_TRUE(M.Process(Key(1, 2, 0)).empty());
}
TEST(DeviceInputTests, DuplicateActionBindingsReportOneFinalTransition) {
    FInputMapper M;
    M.SetContexts({{"UI",
                    1,
                    true,
                    {{"Action", EInputKind::Key, 1, 1, 0}, {"Action", EInputKind::Key, 1, 1, 0}}}});
    EXPECT_EQ(M.Process(Key(1, 1, 1)).size(), 1u);
    EXPECT_EQ(M.Cancel().size(), 1u);
}

TEST(DeviceInputTests, ImeTextPreservesHindiEmojiAndEmbeddedNull) {
    EXPECT_EQ(PlatformTextToUtf8(u"LSG \u0939\u093f\u0928\u094d\u0926\u0940 \U0001f600"),
              "LSG \xe0\xa4\xb9\xe0\xa4\xbf\xe0\xa4\xa8\xe0\xa5\x8d\xe0\xa4\xa6\xe0\xa5\x80 "
              "\xf0\x9f\x98\x80");
    const char16_t Text[] = {u'A', 0, u'B'};
    EXPECT_EQ(PlatformTextToUtf8(std::u16string_view(Text, 3)), std::string("A\0B", 3));
}
TEST(DeviceInputTests, ImeTextReplacesUnpairedSurrogates) {
    const char16_t Text[] = {0xd800, u'A', 0xdc00};
    EXPECT_EQ(PlatformTextToUtf8(std::u16string_view(Text, 3)),
              "\xef\xbf\xbd"
              "A"
              "\xef\xbf\xbd");
}
