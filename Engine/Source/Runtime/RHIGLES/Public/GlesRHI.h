#pragma once

#include "RHIDevice.h"

/**
 * Creates a GLES 3.2 RHI on the calling game thread's current EGL context.
 * EGL/window ownership stays with the platform. Destroy all resources and the
 * device while that context is current, before releasing/recreating EGL.
 * Swapchains render to an owned texture and blit/present to the current EGL surface.
 */
TUniquePtr<IRHIDevice> CreateGlesRHIDevice();
