#pragma once

#include <cstdint>
#include <string>
#include <string_view>

/** Standard UTF-8 conversion for Android's UTF-16 editable snapshots.
 * Replaces unpaired surrogates with U+FFFD, preserving embedded NULs. */
inline std::string PlatformTextToUtf8(std::u16string_view Text) {
    std::string Result;
    for (std::size_t I = 0; I < Text.size(); ++I) {
        std::uint32_t C = Text[I];
        if (C >= 0xd800 && C <= 0xdbff && I + 1 < Text.size() && Text[I + 1] >= 0xdc00 &&
            Text[I + 1] <= 0xdfff) {
            C = 0x10000 + ((C - 0xd800) << 10) + (Text[++I] - 0xdc00);
        } else if (C >= 0xd800 && C <= 0xdfff)
            C = 0xfffd;
        if (C < 0x80)
            Result.push_back(static_cast<char>(C));
        else {
            if (C >= 0x10000) Result.push_back(static_cast<char>(0xf0 | (C >> 18)));
            if (C >= 0x800)
                Result.push_back(static_cast<char>((C < 0x10000 ? 0xe0 : 0x80) |
                                                   ((C >> 12) & (C < 0x10000 ? 0x0f : 0x3f))));
            Result.push_back(static_cast<char>((C < 0x800 ? 0xc0 : 0x80) |
                                               ((C >> 6) & (C < 0x800 ? 0x1f : 0x3f))));
            Result.push_back(static_cast<char>(0x80 | (C & 0x3f)));
        }
    }
    return Result;
}
