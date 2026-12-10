#pragma once

#include "Serialization/ObjectArchive.h"

/** Readable versioned JSON snapshots. Uses binary archive staging and schema validation.
 * Same game-thread, reference, default and lifetime rules as FBinaryObjectArchive.
 * Integer tokens retain all 64 bits. Nonfinite floats use a bit-pattern string.
 * Strings must be valid UTF-8. Output and destination remain untouched on failure.
 */
struct FJsonObjectArchive {
    static constexpr uint32 Version = 1;
    static bool Save(const FObjectRegistry& Registry, LString& OutJson, LString& OutError,
                     const FArchiveLimits& Limits = {});
    static bool Load(const LString& Json, FObjectRegistry& Registry, LString& OutError,
                     const FArchiveLimits& Limits = {});
    static bool Load(const LString& Json, FObjectRegistry& Registry, FReflectionRegistry& Types,
                     LString& OutError, const FArchiveLimits& Limits = {});
    /** Atomic replacement through FPlatformFile. */
    static bool SaveFile(const LString& Path, const FObjectRegistry& Registry, LString& OutError,
                         const FArchiveLimits& Limits = {});
    static bool LoadFile(const LString& Path, FObjectRegistry& Registry, LString& OutError,
                         const FArchiveLimits& Limits = {});
};
