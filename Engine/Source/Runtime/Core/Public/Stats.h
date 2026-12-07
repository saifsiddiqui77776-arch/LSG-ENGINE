#pragma once

#include <atomic>

#include "Containers/Array.h"
#include "CoreTypes.h"
#include "Logging.h"
#include "Time.h"

/**
 * A named, thread-safe 64-bit counter that registers itself in FStatRegistry for its whole
 * lifetime. Use it for things like "draw calls this frame" (Add/Reset) or "live textures"
 * (Increment/Decrement). Add and Set also keep the highest value seen (the peak).
 *
 * Name and Group are not copied: pass string literals (or strings that outlive the counter).
 * Updates use relaxed atomics, so they are cheap enough for hot paths.
 */
class FStatCounter {
public:
    FStatCounter(const char* InName, const char* InGroup);
    ~FStatCounter();

    FStatCounter(const FStatCounter&) = delete;
    FStatCounter& operator=(const FStatCounter&) = delete;

    void Add(int64 Delta) {
        const int64 NewValue = Value.fetch_add(Delta, std::memory_order_relaxed) + Delta;
        RaisePeak(NewValue);
    }
    void Increment() { Add(1); }
    void Decrement() { Add(-1); }
    void Set(int64 NewValue) {
        Value.store(NewValue, std::memory_order_relaxed);
        RaisePeak(NewValue);
    }

    int64 Get() const { return Value.load(std::memory_order_relaxed); }
    /** Highest value after an Add or Set since the last Reset (starts at 0). */
    int64 GetPeak() const { return Peak.load(std::memory_order_relaxed); }

    /** Sets value and peak back to 0. */
    void Reset() {
        Value.store(0, std::memory_order_relaxed);
        Peak.store(0, std::memory_order_relaxed);
    }
    /** Sets the peak to the current value. */
    void ResetPeak() { Peak.store(Get(), std::memory_order_relaxed); }

    const char* GetName() const { return Name; }
    const char* GetGroup() const { return Group; }

private:
    void RaisePeak(int64 Candidate) {
        int64 Current = Peak.load(std::memory_order_relaxed);
        while (Candidate > Current &&
               !Peak.compare_exchange_weak(Current, Candidate, std::memory_order_relaxed)) {
        }
    }

    const char* Name;
    const char* Group;
    std::atomic<int64> Value{0};
    std::atomic<int64> Peak{0};
};

/** Copy of one counter's state at the time of the snapshot. */
struct FStatSnapshot {
    const char* Name = "";
    const char* Group = "";
    int64 Value = 0;
    int64 Peak = 0;
};

/**
 * Global list of all live FStatCounter objects. Thread-safe. The registry uses the C++ heap
 * directly (never LMalloc), so counters may be used from inside the allocator itself.
 */
class FStatRegistry {
public:
    /** Number of live counters. */
    static int32 Count();

    /** First counter with exactly this name (case-sensitive), or nullptr. The pointer is only
     *  valid while that counter lives. */
    static FStatCounter* Find(const char* Name);

    /** All counters, sorted by group and then by name. */
    static TArray<FStatSnapshot> Snapshot();

    /** Resets counters of one group, or all counters when Group is nullptr. Gauges that mirror
     *  live state (such as the "Memory" group) should not be reset. */
    static void ResetAll(const char* Group = nullptr);

    /** Writes one Display line per counter to the log. */
    static void Log(const FLogCategory& Category = LogCore);
};

/** Adds the lifetime of the object, in microseconds, to a counter. */
class FScopedStatTimer {
public:
    explicit FScopedStatTimer(FStatCounter& InCounter)
        : Counter(InCounter), StartSeconds(FPlatformTime::Seconds()) {}

    ~FScopedStatTimer() {
        Counter.Add(static_cast<int64>((FPlatformTime::Seconds() - StartSeconds) * 1000000.0));
    }

    FScopedStatTimer(const FScopedStatTimer&) = delete;
    FScopedStatTimer& operator=(const FScopedStatTimer&) = delete;

private:
    FStatCounter& Counter;
    double StartSeconds;
};

/** Defines a global counter: DEFINE_STAT_COUNTER(GStatDrawCalls, "DrawCalls", "Renderer"); */
#define DEFINE_STAT_COUNTER(Var, Name, Group) FStatCounter Var(Name, Group)
/** Declares a counter defined elsewhere (put in a header). */
#define DECLARE_STAT_COUNTER(Var) extern FStatCounter Var

#define LSG_STAT_CONCAT_INNER(A, B) A##B
#define LSG_STAT_CONCAT(A, B) LSG_STAT_CONCAT_INNER(A, B)
/** Times the rest of the enclosing scope into a counter (microseconds). */
#define SCOPE_STAT_TIMER(Counter) \
    FScopedStatTimer LSG_STAT_CONCAT(LsgStatTimer_, __LINE__)(Counter)
