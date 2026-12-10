#include "DeviceInput.h"

#include <algorithm>
#include <cmath>
#include <utility>

void FInputMapper::SetContexts(std::vector<FInputContext> NewContexts) {
    States.clear();
    Contexts = std::move(NewContexts);
    std::stable_sort(Contexts.begin(), Contexts.end(),
                     [](const auto& A, const auto& B) { return A.Priority > B.Priority; });
}
float FInputMapper::Value(const std::string& Name) const {
    float Sum = 0;
    for (const auto& S : States)
        if (Contexts[S.Context].Bindings[S.Binding].Name == Name) Sum += S.Value;
    return std::clamp(Sum, -1.0f, 1.0f);
}
std::vector<FMappedInput> FInputMapper::Changes(const std::vector<std::string>& Names,
                                                const std::vector<float>& Before) const {
    std::vector<FMappedInput> Result;
    for (std::size_t I = 0; I < Names.size(); ++I) {
        const float After = Value(Names[I]);
        if (After != Before[I])
            Result.push_back(
                {Names[I], After, Before[I] == 0 && After != 0, Before[I] != 0 && After == 0});
    }
    return Result;
}
std::vector<FMappedInput> FInputMapper::Process(const FDeviceEvent& E) {
    if (!std::isfinite(E.Value)) return {};
    std::vector<std::string> Names;
    std::vector<float> Before;
    for (std::size_t C = 0; C < Contexts.size(); ++C) {
        bool bMatched = false;
        for (std::size_t B = 0; B < Contexts[C].Bindings.size(); ++B) {
            const auto& Binding = Contexts[C].Bindings[B];
            if (Binding.Kind != E.Kind || Binding.Code != E.Code || !std::isfinite(Binding.Scale) ||
                !std::isfinite(Binding.DeadZone))
                continue;
            bMatched = true;
            if (std::find(Names.begin(), Names.end(), Binding.Name) == Names.end()) {
                Names.push_back(Binding.Name);
                Before.push_back(Value(Binding.Name));
            }
            const float Dead = std::clamp(Binding.DeadZone, 0.0f, 0.99f);
            const float Raw = std::clamp(E.Value, -1.0f, 1.0f);
            const float V =
                std::abs(Raw) <= Dead
                    ? 0
                    : std::copysign((std::abs(Raw) - Dead) / (1 - Dead), Raw) * Binding.Scale;
            auto It = std::find_if(States.begin(), States.end(), [&](const auto& S) {
                return S.Device == E.Device && S.Context == C && S.Binding == B;
            });
            if (It == States.end()) {
                if (V != 0) States.push_back({E.Device, C, B, V});
            } else if (V == 0)
                States.erase(It);
            else
                It->Value = V;
        }
        if (bMatched && Contexts[C].bConsume) break;
    }
    return Changes(Names, Before);
}
std::vector<FMappedInput> FInputMapper::Cancel(int Device) {
    std::vector<std::string> Names;
    std::vector<float> Before;
    for (const auto& S : States) {
        const auto& Name = Contexts[S.Context].Bindings[S.Binding].Name;
        if ((Device < 0 || S.Device == Device) &&
            std::find(Names.begin(), Names.end(), Name) == Names.end()) {
            Names.push_back(Name);
            Before.push_back(Value(Name));
        }
    }
    std::erase_if(States, [&](const auto& S) { return Device < 0 || S.Device == Device; });
    return Changes(Names, Before);
}
