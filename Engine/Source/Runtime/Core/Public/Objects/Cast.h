#pragma once

#include <type_traits>

#include "Assert.h"
#include "Objects/Object.h"

/** Checked downcast without RTTI. Returns nullptr when Object is null or not a T. */
template <typename T>
T* Cast(LObject* Object) {
    static_assert(std::is_base_of_v<LObject, T>, "T must derive from LObject");
    return (Object != nullptr && Object->IsA(T::StaticClass())) ? static_cast<T*>(Object) : nullptr;
}

template <typename T>
const T* Cast(const LObject* Object) {
    static_assert(std::is_base_of_v<LObject, T>, "T must derive from LObject");
    return (Object != nullptr && Object->IsA(T::StaticClass())) ? static_cast<const T*>(Object) : nullptr;
}

/** Like Cast, but a wrong type is a fatal error. Null stays null. */
template <typename T>
T* CastChecked(LObject* Object) {
    static_assert(std::is_base_of_v<LObject, T>, "T must derive from LObject");
    if (Object == nullptr) {
        return nullptr;
    }
    check(Object->IsA(T::StaticClass()));
    return static_cast<T*>(Object);
}
