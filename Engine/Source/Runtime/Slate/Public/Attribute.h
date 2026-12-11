#pragma once

#include <functional>
#include <concepts>
#include <utility>

namespace LSG::Slate {
template <class T> class TAttribute {
public:
    TAttribute() = default;
    TAttribute(T InValue) : Value(std::move(InValue)) {}
    TAttribute(std::function<T()> InGetter) : Getter(std::move(InGetter)) {}
    template <class F> requires std::invocable<F> && std::convertible_to<std::invoke_result_t<F>, T>
    TAttribute(F InGetter) : Getter(std::move(InGetter)) {}
    T Get() const { return Getter ? Getter() : Value; }
    bool IsBound() const { return static_cast<bool>(Getter); }
private:
    T Value{};
    std::function<T()> Getter;
};
} // namespace LSG::Slate
