#pragma once
#include "HeaderToolFixture.generated.h"

LENUM(Flags)
enum class EGeneratedMode : uint8 { Idle = 0, Active = 2 };

LSTRUCT()
struct FGeneratedStats {
    FGeneratedStats_GENERATED_BODY()
    LPROPERTY(SaveGame) int32 Count = 0;
};

LCLASS()
class LGeneratedNode final : public LObject {
    LGeneratedNode_GENERATED_BODY()
    LFUNCTION() int32 GetCount() const { return Stats.Count; }

private:
    LPROPERTY() LGeneratedNode* Next = nullptr;
    LPROPERTY() FGeneratedStats Stats;
    LPROPERTY(EditAnywhere, SaveGame) EGeneratedMode Mode = EGeneratedMode::Idle;
};
