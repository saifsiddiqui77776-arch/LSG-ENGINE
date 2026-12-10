#pragma once

#include <cstdint>
#include <string>
#include <vector>

/** Device-independent events. Codes use Android key/axis identifiers on Android.
 * Text and selections use UTF-8 and UTF-16 offsets respectively. Game thread only. */
enum class EInputKind {
    Key,
    Button,
    Axis,
    Pointer,
    Scroll,
    Hover,
    Text,
    Back,
    Memory,
    Thermal,
    Device
};
struct FDeviceEvent {
    EInputKind Kind = EInputKind::Key;
    int Device = 0;
    int Code = 0;
    float Value = 0;
    float X = 0;
    float Y = 0;
    std::string Text;
    int SelectionStart = -1;
    int SelectionEnd = -1;
    int CompositionStart = -1;
    int CompositionEnd = -1;
};

struct FInputBinding {
    std::string Name;
    EInputKind Kind = EInputKind::Key;
    int Code = 0;
    float Scale = 1;
    float DeadZone = 0;
};
struct FInputContext {
    std::string Name;
    int Priority = 0;
    bool bConsume = true;
    std::vector<FInputBinding> Bindings;
};
struct FMappedInput {
    std::string Name;
    float Value = 0;
    bool bPressed = false;
    bool bReleased = false;
};

/** Priority contexts, digital actions and summed/clamped analog axes. Context
 * changes reset held state; callers receive releases through Cancel(). */
class FInputMapper {
   public:
    void SetContexts(std::vector<FInputContext> NewContexts);
    std::vector<FMappedInput> Process(const FDeviceEvent& Event);
    std::vector<FMappedInput> Cancel(int Device = -1);
    float Value(const std::string& Name) const;

   private:
    struct FState {
        int Device;
        std::size_t Context;
        std::size_t Binding;
        float Value;
    };
    std::vector<FInputContext> Contexts;
    std::vector<FState> States;
    std::vector<FMappedInput> Changes(const std::vector<std::string>& Names,
                                      const std::vector<float>& Before) const;
};
