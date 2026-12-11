#pragma once

#include "Containers/LString.h"
class IRHIDevice;
class FLitCubeRenderer;
/** Debug acceptance: 512x384, camera/time=0.5, top-left RGBA8, real shared scene/pipeline. */
bool WriteShaderAcceptanceImage(IRHIDevice& Device, FLitCubeRenderer& Cube, const LString& Path);
