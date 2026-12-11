#pragma once

#include "RHICommandList.h"

/** Device-owned submission queue. Queue access and command recording use the game thread.
 * Backends may map multiple queue types to one physical queue, preserving submission order. */
class IRHIQueue {
public:
    virtual ~IRHIQueue() = default;
    virtual EQueueType GetType() const = 0;
    virtual bool Submit(IRHICommandList* Commands, IRHIFence* SignalFence = nullptr) = 0;
    virtual bool WaitIdle() = 0;
};
