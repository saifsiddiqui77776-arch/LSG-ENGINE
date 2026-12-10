#include "CrashReport.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <limits>
#include <string>

namespace {

std::string FormatHeader(int Signal, int Code, std::uintptr_t Address, std::int64_t Pid,
                         std::int64_t Tid) {
    char Buffer[160] = {};
    CrashReport::FormatHeader(Buffer, sizeof(Buffer), Signal, Code, Address, Pid, Tid);
    return std::string(Buffer);
}

std::string FormatFrame(std::uintptr_t Frame) {
    char Buffer[48] = {};
    CrashReport::FormatFrame(Buffer, sizeof(Buffer), Frame);
    return std::string(Buffer);
}

}  // namespace

TEST(CrashReportTests, HeaderContainsAllFieldsAndFixedWidthAddress) {
    const auto Text = FormatHeader(11, 1, static_cast<std::uintptr_t>(0x1234), 4321, 8765);
    const std::string Expected = sizeof(std::uintptr_t) == 8
                                     ? "signal=11 code=1 pid=4321 tid=8765 addr=0x0000000000001234\n"
                                     : "signal=11 code=1 pid=4321 tid=8765 addr=0x00001234\n";
    EXPECT_EQ(Expected, Text);
}

TEST(CrashReportTests, NegativeAndExtremeValuesStayDefined) {
    char Buffer[200] = {};
    CrashReport::FormatHeader(Buffer, sizeof(Buffer), -1, -2,
                              static_cast<std::uintptr_t>(0),
                              std::numeric_limits<std::int64_t>::min(),
                              std::numeric_limits<std::int64_t>::max());
    const std::string Text(Buffer);
    EXPECT_NE(std::string::npos, Text.find("signal=-1 code=-2 pid=-9223372036854775808"));
    EXPECT_NE(std::string::npos, Text.find("tid=9223372036854775807"));
    EXPECT_NE(std::string::npos, Text.find("addr=0x0000000000000000"));
}

TEST(CrashReportTests, HeaderAndFrameTruncateButStayTerminated) {
    char Header[12];
    std::memset(Header, 'x', sizeof(Header));
    CrashReport::FormatHeader(Header, sizeof(Header), 11, 1, 0, 1, 2);
    EXPECT_EQ(std::string("signal=11 c"), std::string(Header));

    char Tiny[1] = {'x'};
    CrashReport::FormatFrame(Tiny, sizeof(Tiny), 123);
    EXPECT_EQ(std::string(""), std::string(Tiny));

    char Zero[4] = {'x', 'x', 'x', 'x'};
    CrashReport::FormatFrame(Zero, 0, 123);
    EXPECT_EQ('x', Zero[0]) << "a zero size must not touch the buffer";
}

TEST(CrashReportTests, FrameUsesFixedWidthHex) {
    EXPECT_EQ(sizeof(std::uintptr_t) == 8 ? "  0x0000000000000abc\n" : "  0x00000abc\n",
              FormatFrame(static_cast<std::uintptr_t>(0xabc)));
    EXPECT_EQ(sizeof(std::uintptr_t) == 8 ? "  0xffffffffffffffff\n" : "  0xffffffff\n",
              FormatFrame(~static_cast<std::uintptr_t>(0)));
}

TEST(CrashReportTests, PathJoinsExactlyOneSlash) {
    char Buffer[64] = {};
    CrashReport::FormatPath(Buffer, sizeof(Buffer), "/data/files", "crash/native.txt");
    EXPECT_EQ("/data/files/crash/native.txt", std::string(Buffer));

    CrashReport::FormatPath(Buffer, sizeof(Buffer), "", "crash/native.txt");
    EXPECT_EQ("crash/native.txt", std::string(Buffer));

    CrashReport::FormatPath(Buffer, sizeof(Buffer), nullptr, nullptr);
    EXPECT_EQ("", std::string(Buffer));
}

TEST(CrashReportTests, NullBufferIsIgnored) {
    CrashReport::FormatHeader(nullptr, 32, 11, 0, 0, 1, 1);
    CrashReport::FormatFrame(nullptr, 32, 0);
    CrashReport::FormatPath(nullptr, 32, "a", "b");
    SUCCEED();
}
