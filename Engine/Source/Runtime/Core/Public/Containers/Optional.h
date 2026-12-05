#pragma once

#include <optional>
#include <utility>

#include "Assert.h"
#include "CoreTypes.h"

/** Value that may or may not be set (Unreal-style API over std::optional). */
template <typename T>
class TOptional {
public:
    TOptional() = default;
    TOptional(const T& Value) : Storage(Value) {}
    TOptional(T&& Value) : Storage(std::move(Value)) {}

    bool IsSet() const { return Storage.has_value(); }
    explicit operator bool() const { return IsSet(); }

    T& GetValue() {
        check(IsSet());
        return *Storage;
    }
    const T& GetValue() const {
        check(IsSet());
        return *Storage;
    }

    T Get(const T& DefaultValue) const { return IsSet() ? *Storage : DefaultValue; }

    template <typename... Args>
    T& Emplace(Args&&... InArgs) {
        return Storage.emplace(std::forward<Args>(InArgs)...);
    }

    void Reset() { Storage.reset(); }

    bool operator==(const TOptional& Other) const { return Storage == Other.Storage; }

private:
    std::optional<T> Storage;
};
