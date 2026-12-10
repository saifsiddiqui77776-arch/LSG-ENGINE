#pragma once

#include <cstdint>
#include <string>
#include <vector>

/** Results of the Android document pickers, delivered by the shell. */
enum class EAndroidStorageKind : int { Import = 0, Export = 1, Tree = 2 };

struct FAndroidStorageEvent {
    int RequestId = 0;
    EAndroidStorageKind Kind = EAndroidStorageKind::Import;
    bool bOk = false;
    std::string Uri;
    std::string Name;
    std::string Path;  ///< app-private imported path for Import
    std::string Error;
    std::int64_t Bytes = 0;
};

/** Game-thread drain of picker results. The shell may append while rendering is paused. */
std::vector<FAndroidStorageEvent> DrainAndroidStorageEvents();
