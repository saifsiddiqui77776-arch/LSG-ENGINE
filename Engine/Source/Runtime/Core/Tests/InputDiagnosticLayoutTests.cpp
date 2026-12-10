#include <gtest/gtest.h>

#include "InputDiagnosticLayout.h"

TEST(InputDiagnosticLayoutTests, HeaderEditableAndBodyDoNotOverlap) {
    FPlatformWindow W;
    W.SetMetrics(2400, 1080, 3, {110, 110, 0, 96});
    const FInputDiagnosticLayout Hidden(W);
    EXPECT_EQ(Hidden.HeaderBottom, 175);
    const int EditorBottom = Hidden.HeaderBottom + 192;
    const FInputDiagnosticLayout Visible(W, EditorBottom);
    EXPECT_GT(Visible.BodyTop, EditorBottom);
    EXPECT_EQ(Visible.HeaderTop, Hidden.HeaderTop);
    EXPECT_EQ(Hidden.BodyTop, Hidden.HeaderBottom);
}

TEST(InputDiagnosticLayoutTests, OnlyWholeRowsBeforeFooterAreAccepted) {
    for (float Density : {1.0f, 2.5f, 3.0f}) {
        FPlatformWindow W;
        W.SetMetrics(1200, 600, Density, {30, 20, 10, 40});
        const FInputDiagnosticLayout Layout(W, 200);
        int Y = Layout.BodyTop;
        while (Layout.FitsRow(Y)) Y += Layout.Line;
        EXPECT_LE(Y, Layout.FooterTop);
        EXPECT_FALSE(Layout.FitsRow(Layout.FooterTop - Layout.Line + 1));
        EXPECT_TRUE(Layout.FitsRow(Layout.FooterTop - Layout.Line));
    }
}

TEST(InputDiagnosticLayoutTests, SmallImeViewportDoesNotDrawRowsUnderFooter) {
    FPlatformWindow W;
    W.SetMetrics(800, 200, 3, {0, 10, 0, 30});
    const FInputDiagnosticLayout Layout(W, 190);
    EXPECT_FALSE(Layout.FitsRow(Layout.BodyTop));
}
