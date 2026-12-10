package com.lsg.engine

/** Read-only native snapshots for the physical-device instrumentation suite. */
object DebugInputProbe {
    external fun snapshot(): LongArray
}
