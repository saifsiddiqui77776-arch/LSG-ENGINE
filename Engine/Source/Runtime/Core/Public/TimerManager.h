#pragma once

#include <utility>

#include "Containers/Array.h"
#include "CoreTypes.h"
#include "Delegates.h"

DECLARE_DELEGATE(FTimerDelegate);

/** Id of a timer inside one FTimerManager. Default-constructed handles are invalid. */
struct FTimerHandle {
    uint64 Id = 0;

    bool IsValid() const { return Id != 0; }
    void Invalidate() { Id = 0; }

    friend bool operator==(FTimerHandle A, FTimerHandle B) { return A.Id == B.Id; }
    friend bool operator!=(FTimerHandle A, FTimerHandle B) { return A.Id != B.Id; }
};

/**
 * Game-thread timers driven by Tick(DeltaSeconds); there is no real clock inside, so tests and
 * paused or slow-motion worlds are fully deterministic. A world owns one manager.
 *
 * - One-shot and looping timers; looping timers keep a fixed rhythm (no drift) and fire several
 *   times in one Tick if the delta is larger than the rate.
 * - Timers fire in order of their due time, ties in creation order.
 * - Callbacks may call SetTimer, ClearTimer, PauseTimer and so on, even for their own timer.
 *   A timer created inside a callback with a due time already reached fires in the same Tick.
 * - At most MaxFiresPerTick callbacks run per Tick; the rest run on the next Tick. This keeps a
 *   tiny looping rate and a huge delta from freezing the game.
 * Not thread-safe. Lookup is a linear scan (fine for the few hundred timers a game uses).
 */
class FTimerManager {
public:
    FTimerManager() = default;
    FTimerManager(const FTimerManager&) = delete;
    FTimerManager& operator=(const FTimerManager&) = delete;

    static constexpr int32 MaxFiresPerTick = 1000;

    /**
     * Starts a timer that calls Callback after FirstDelaySeconds (default: RateSeconds), then
     * every RateSeconds if bLoop. Returns an invalid handle if the callback is unbound or the
     * rate is not positive.
     */
    FTimerHandle SetTimer(const FTimerDelegate& Callback, double RateSeconds, bool bLoop = false,
                          double FirstDelaySeconds = -1.0) {
        if (!Callback.IsBound() || !(RateSeconds > 0.0)) {
            return FTimerHandle();
        }
        FTimer Timer;
        Timer.Id = ++LastId;
        Timer.Callback = Callback;
        Timer.Rate = RateSeconds;
        Timer.bLoop = bLoop;
        Timer.ExpireTime = Now + (FirstDelaySeconds >= 0.0 ? FirstDelaySeconds : RateSeconds);
        Timers.Add(std::move(Timer));
        FTimerHandle Handle;
        Handle.Id = LastId;
        return Handle;
    }

    /** Same as SetTimer with a lambda (or any copyable callable taking no arguments). */
    template <typename Functor>
    FTimerHandle SetTimerLambda(Functor&& InFunctor, double RateSeconds, bool bLoop = false,
                                double FirstDelaySeconds = -1.0) {
        FTimerDelegate Delegate;
        Delegate.BindLambda(std::forward<Functor>(InFunctor));
        return SetTimer(Delegate, RateSeconds, bLoop, FirstDelaySeconds);
    }

    /** Removes the timer and invalidates the handle. Safe with an invalid or finished handle. */
    void ClearTimer(FTimerHandle& Handle) {
        const int32 Index = FindIndex(Handle);
        if (Index != INDEX_NONE) {
            Timers.RemoveAt(Index);
        }
        Handle.Invalidate();
    }

    void ClearAllTimers() { Timers.Reset(); }

    bool TimerExists(FTimerHandle Handle) const { return FindIndex(Handle) != INDEX_NONE; }

    /** True if the timer exists and is not paused. */
    bool IsTimerActive(FTimerHandle Handle) const {
        const int32 Index = FindIndex(Handle);
        return Index != INDEX_NONE && !Timers[Index].bPaused;
    }

    bool IsTimerPaused(FTimerHandle Handle) const {
        const int32 Index = FindIndex(Handle);
        return Index != INDEX_NONE && Timers[Index].bPaused;
    }

    void PauseTimer(FTimerHandle Handle) {
        const int32 Index = FindIndex(Handle);
        if (Index != INDEX_NONE && !Timers[Index].bPaused) {
            FTimer& Timer = Timers[Index];
            Timer.PausedRemaining = Timer.ExpireTime > Now ? Timer.ExpireTime - Now : 0.0;
            Timer.bPaused = true;
        }
    }

    void UnPauseTimer(FTimerHandle Handle) {
        const int32 Index = FindIndex(Handle);
        if (Index != INDEX_NONE && Timers[Index].bPaused) {
            FTimer& Timer = Timers[Index];
            Timer.ExpireTime = Now + Timer.PausedRemaining;
            Timer.bPaused = false;
        }
    }

    /** Seconds until the next call, or -1 if the timer does not exist. */
    double GetTimerRemaining(FTimerHandle Handle) const {
        const int32 Index = FindIndex(Handle);
        if (Index == INDEX_NONE) {
            return -1.0;
        }
        const FTimer& Timer = Timers[Index];
        if (Timer.bPaused) {
            return Timer.PausedRemaining;
        }
        return Timer.ExpireTime > Now ? Timer.ExpireTime - Now : 0.0;
    }

    /** The rate the timer was created with, or -1 if the timer does not exist. */
    double GetTimerRate(FTimerHandle Handle) const {
        const int32 Index = FindIndex(Handle);
        return Index == INDEX_NONE ? -1.0 : Timers[Index].Rate;
    }

    int32 GetNumTimers() const { return Timers.Num(); }

    /** Total seconds passed to Tick so far. */
    double GetTimeSeconds() const { return Now; }

    /** Advances time and runs every timer that became due. Negative deltas count as zero. */
    void Tick(double DeltaSeconds) {
        if (DeltaSeconds > 0.0) {
            Now += DeltaSeconds;
        }
        for (int32 Fired = 0; Fired < MaxFiresPerTick; ++Fired) {
            const int32 Index = FindNextDue();
            if (Index == INDEX_NONE) {
                return;
            }
            // Copy the callback out first: it may clear its own timer or add timers.
            FTimerDelegate Callback = Timers[Index].Callback;
            if (Timers[Index].bLoop) {
                Timers[Index].ExpireTime += Timers[Index].Rate;
            } else {
                Timers.RemoveAt(Index);
            }
            Callback.Execute();
        }
    }

private:
    struct FTimer {
        uint64 Id = 0;
        FTimerDelegate Callback;
        double Rate = 0.0;
        double ExpireTime = 0.0;
        double PausedRemaining = 0.0;
        bool bLoop = false;
        bool bPaused = false;
    };

    int32 FindIndex(FTimerHandle Handle) const {
        if (!Handle.IsValid()) {
            return INDEX_NONE;
        }
        for (int32 I = 0; I < Timers.Num(); ++I) {
            if (Timers[I].Id == Handle.Id) {
                return I;
            }
        }
        return INDEX_NONE;
    }

    /** Index of the due, unpaused timer with the earliest due time (ties: lowest id). */
    int32 FindNextDue() const {
        int32 Best = INDEX_NONE;
        for (int32 I = 0; I < Timers.Num(); ++I) {
            const FTimer& T = Timers[I];
            if (T.bPaused || T.ExpireTime > Now) {
                continue;
            }
            if (Best == INDEX_NONE || T.ExpireTime < Timers[Best].ExpireTime ||
                (T.ExpireTime == Timers[Best].ExpireTime && T.Id < Timers[Best].Id)) {
                Best = I;
            }
        }
        return Best;
    }

    TArray<FTimer> Timers;
    double Now = 0.0;
    uint64 LastId = 0;
};
