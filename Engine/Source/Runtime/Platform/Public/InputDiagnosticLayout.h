#pragma once

#include <algorithm>
#include <cmath>

#include "PlatformWindow.h"

/** Pixel bounds shared by diagnostic rows. The editable begins below HeaderBottom;
 * rows after the header start below its reported bottom and end before FooterTop. */
struct FInputDiagnosticLayout {
    int Scale;
    int Line;
    int HeaderTop;
    int HeaderBottom;
    int BodyTop;
    int FooterTop;
    explicit FInputDiagnosticLayout(const FPlatformWindow& W, int EditorBottom = 0)
        : Scale(std::max(1, static_cast<int>(std::round(1.5f * W.Density)))),
          Line(9 * Scale),
          HeaderTop(W.SafeArea.Top + 4 * Scale),
          HeaderBottom(HeaderTop + Line),
          BodyTop(std::max(HeaderBottom, EditorBottom > 0 ? EditorBottom + Scale : 0)),
          FooterTop(std::max(W.SafeArea.Top,
                             W.Height - W.SafeArea.Bottom - static_cast<int>(40 * W.Density))) {}
    bool FitsRow(int Y) const { return Y >= HeaderTop && Y + Line <= FooterTop; }
};
