#pragma once

#include "Containers/Array.h"
#include "CoreTypes.h"
#include "Math/MathUtils.h"

enum class ECurveInterp : uint8 { Linear, Constant, Cubic };

/** One key of a float curve. InterpMode controls the segment that starts at this key. */
struct FCurveKey {
    float Time = 0.0f;
    float Value = 0.0f;
    float ArriveTangent = 0.0f;
    float LeaveTangent = 0.0f;
    ECurveInterp InterpMode = ECurveInterp::Linear;
};

/**
 * Time -> value curve with sorted keys (Linear, Constant/step and Cubic Hermite segments).
 * Before the first key and after the last key the value is held constant.
 */
class FFloatCurve {
public:
    int32 GetNumKeys() const { return Keys.Num(); }
    const FCurveKey& GetKey(int32 Index) const { return Keys[Index]; }
    bool IsEmpty() const { return Keys.Num() == 0; }

    /** Adds a key keeping the keys sorted. A key at the same time is overwritten. Returns its index. */
    int32 AddKey(float Time, float Value, ECurveInterp Mode = ECurveInterp::Linear) {
        FCurveKey Key;
        Key.Time = Time;
        Key.Value = Value;
        Key.InterpMode = Mode;
        int32 Index = 0;
        while (Index < Keys.Num() && Keys[Index].Time < Time) {
            ++Index;
        }
        if (Index < Keys.Num() && Keys[Index].Time == Time) {
            Keys[Index] = Key;
            return Index;
        }
        Keys.Insert(Key, Index);
        return Index;
    }

    void SetKeyTangents(int32 Index, float Arrive, float Leave) {
        Keys[Index].ArriveTangent = Arrive;
        Keys[Index].LeaveTangent = Leave;
    }

    /** Smooth tangents: slope between the neighbours; first and last key get a flat tangent. */
    void AutoSetTangents() {
        const int32 Num = Keys.Num();
        for (int32 I = 0; I < Num; ++I) {
            float Slope = 0.0f;
            if (I > 0 && I < Num - 1) {
                const float Dt = Keys[I + 1].Time - Keys[I - 1].Time;
                Slope = Dt > 0.0f ? (Keys[I + 1].Value - Keys[I - 1].Value) / Dt : 0.0f;
            }
            Keys[I].ArriveTangent = Slope;
            Keys[I].LeaveTangent = Slope;
        }
    }

    /** Value at Time; DefaultValue when the curve has no keys. */
    float Eval(float Time, float DefaultValue = 0.0f) const {
        const int32 Num = Keys.Num();
        if (Num == 0) {
            return DefaultValue;
        }
        if (Time <= Keys[0].Time) {
            return Keys[0].Value;
        }
        if (Time >= Keys[Num - 1].Time) {
            return Keys[Num - 1].Value;
        }
        int32 I = 0;
        while (I + 1 < Num && Keys[I + 1].Time <= Time) {
            ++I;
        }
        const FCurveKey& A = Keys[I];
        const FCurveKey& B = Keys[I + 1];
        const float Dt = B.Time - A.Time;
        const float S = (Time - A.Time) / Dt;
        switch (A.InterpMode) {
            case ECurveInterp::Constant:
                return A.Value;
            case ECurveInterp::Cubic: {
                const float S2 = S * S;
                const float S3 = S2 * S;
                const float H00 = 2.0f * S3 - 3.0f * S2 + 1.0f;
                const float H10 = S3 - 2.0f * S2 + S;
                const float H01 = -2.0f * S3 + 3.0f * S2;
                const float H11 = S3 - S2;
                return H00 * A.Value + H10 * Dt * A.LeaveTangent + H01 * B.Value +
                       H11 * Dt * B.ArriveTangent;
            }
            case ECurveInterp::Linear:
                break;
        }
        return FMath::Lerp(A.Value, B.Value, S);
    }

    /** Time of the first and last key. Returns false for an empty curve. */
    bool GetTimeRange(float& OutMin, float& OutMax) const {
        if (Keys.Num() == 0) {
            return false;
        }
        OutMin = Keys[0].Time;
        OutMax = Keys.Last().Time;
        return true;
    }

private:
    TArray<FCurveKey> Keys;
};
