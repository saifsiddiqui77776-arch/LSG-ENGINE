#pragma once

#include "Widget.h"
#include "SlateText.h"
#include <array>

namespace LSG::Slate {
/** std430 ABI: ten vec4 values, shared by Vulkan and GLES. */
struct FSlateInstance {
    std::array<float, 4> Bounds{}, UV{}, Color{}, EndColor{}, Params{}, Transform{}, Clip{}, RoundedClip{}, Extra{}, Reserved{};
};
struct FSlateBatch { std::uint32_t First = 0, Count = 0; int Texture = -1; FRect Scissor; FRect Mask{}; float MaskRadius = 0; };
struct FSlateBatchData { std::vector<FSlateInstance> Instances; std::vector<FSlateBatch> Batches; };
/** Preserves painter order; adjacent compatible quads become one instanced draw. */
class FSlateBatcher {
public:
    static constexpr std::size_t MaxInstances = 65536;
    FSlateBatchData Build(const FDrawList& Draw, FSlateText& Text, float Scale = 1, FVector2 Offset = {});
private:
    FSlateBatchData Data;
    void Quad(const FDrawElement& Element, FRect Bounds, FRect UV, int Texture, float Mode, float Scale, FVector2 Offset);
};
} // namespace LSG::Slate
