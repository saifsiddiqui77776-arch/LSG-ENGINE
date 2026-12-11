#include <gtest/gtest.h>

#include <cstdio>

#include "Logging.h"

namespace {

// Android still logs normally; mirror messages so the existing death-test
// stderr matchers and a redirected command-line report can see them too.
void WriteDeviceLog(const FLogCategory& Category, ELogVerbosity, const char* Message) {
    std::fprintf(stderr, "[%s] %s\n", Category.Name, Message);
}

}  // namespace

int main(int Argc, char** Argv) {
    const FLogSink Previous = SetLogSink(&WriteDeviceLog);
    ::testing::InitGoogleTest(&Argc, Argv);
    const int Result = RUN_ALL_TESTS();
    SetLogSink(Previous);
    return Result;
}
