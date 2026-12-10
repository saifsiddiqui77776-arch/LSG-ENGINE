#pragma once

#include <span>

#include "Serialization/BinaryArchive.h"

class FObjectRegistry;
class FReflectionRegistry;

/** Versioned binary snapshot of a registry's persistent objects and their reflected values.
 * Game-thread safe point only: keep objects, flags, reflection and references quiescent throughout.
 * Saves names, GUIDs, classes, local outers and Public/Standalone/Transactional flags. Runtime flags
 * (including Rooted) are not restored; root loaded objects before the next garbage collection.
 * Transient, PendingKill and class-default objects and their descendants are omitted. A persistent
 * reference or outer outside the snapshot fails rather than losing data. Names containing '.' fail.
 * Weak/soft properties and maps are not reflected yet, so they are outside this format's scope.
 * Load stages a complete graph, fixes forward/cyclic references, then adds it to the destination.
 * Path/GUID conflicts fail; existing objects and output buffers are untouched on any failure.
 * Register native/generated classes before loading. Missing fields use class/struct defaults;
 * unknown fields are skipped, while incompatible types and newer format versions fail explicitly.
 */
struct FBinaryObjectArchive {
    static constexpr uint32 Magic = 0x4247534cu;  // "LSGB"
    static constexpr uint32 Version = 1;

    static bool Save(const FObjectRegistry& Registry, TArray<uint8>& OutData, LString& OutError,
                     const FArchiveLimits& Limits = {});
    static bool Load(std::span<const uint8> Data, FObjectRegistry& Registry, LString& OutError,
                     const FArchiveLimits& Limits = {});
    static bool Load(std::span<const uint8> Data, FObjectRegistry& Registry, FReflectionRegistry& Types,
                     LString& OutError, const FArchiveLimits& Limits = {});
    static bool Load(const TArray<uint8>& Data, FObjectRegistry& Registry, LString& OutError,
                     const FArchiveLimits& Limits = {}) {
        return Load({Data.GetData(), static_cast<std::size_t>(Data.Num())}, Registry, OutError, Limits);
    }
    /** Uses FPlatformFile's atomic replacement so a failed save preserves the previous file. */
    static bool SaveFile(const LString& Path, const FObjectRegistry& Registry, LString& OutError,
                         const FArchiveLimits& Limits = {});
    static bool LoadFile(const LString& Path, FObjectRegistry& Registry, LString& OutError,
                         const FArchiveLimits& Limits = {});
};
