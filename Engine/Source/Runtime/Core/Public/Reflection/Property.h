#pragma once

#include <cmath>
#include <cstddef>
#include <functional>
#include <limits>
#include <memory>
#include <new>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "Containers/Array.h"
#include "Containers/LString.h"
#include "CoreTypes.h"
#include "Math/Color.h"
#include "Math/Quat.h"
#include "Math/Vector.h"
#include "Math/Vector2D.h"
#include "Name.h"
#include "Serialization/BinaryArchive.h"
#include "Templates/SmartPointers.h"

class FObjectRegistry;
class LClass;
class LEnum;
class LObject;
class LStruct;

/** Editor / serialization behaviour of a property (bit flags). */
enum class EPropertyFlags : uint32 {
    None = 0,
    EditAnywhere = 1u << 0,
    VisibleAnywhere = 1u << 1,
    BlueprintReadWrite = 1u << 2,
    BlueprintReadOnly = 1u << 3,
    Transient = 1u << 4,
    SaveGame = 1u << 5,
    Config = 1u << 6,
    AdvancedDisplay = 1u << 7,
};

constexpr EPropertyFlags operator|(EPropertyFlags A, EPropertyFlags B) {
    return static_cast<EPropertyFlags>(static_cast<uint32>(A) | static_cast<uint32>(B));
}
constexpr EPropertyFlags operator&(EPropertyFlags A, EPropertyFlags B) {
    return static_cast<EPropertyFlags>(static_cast<uint32>(A) & static_cast<uint32>(B));
}
constexpr EPropertyFlags operator~(EPropertyFlags A) {
    return static_cast<EPropertyFlags>(~static_cast<uint32>(A));
}

/** Kind of value a property stores. */
enum class EPropertyType : uint8 {
    Bool,
    Int8,
    Int16,
    Int32,
    Int64,
    UInt8,
    UInt16,
    UInt32,
    UInt64,
    Float,
    Double,
    String,
    Name,
    Vector,
    Vector2D,
    Rotator,
    Quat,
    Color,
    LinearColor,
    Enum,
    Struct,
    Object,
    Array,
};

/** Readable type name ("Int32", "Vector", ...), for logs, Details and JSON. */
const char* GetPropertyTypeName(EPropertyType Type);

/** Extra information a text import may need. */
struct FPropertyTextContext {
    /** Used to resolve object references by path. Without it, non-null object imports fail. */
    FObjectRegistry* Registry = nullptr;
};

/** Small text helpers shared by all property types (no locale, no exceptions). */
namespace LSG::ReflectionText {
std::string Trim(const std::string& In);
std::string FormatInt(int64 Value);
std::string FormatUInt(uint64 Value);
/** 9 significant digits: enough to round-trip any float. */
std::string FormatFloat(float Value);
/** 17 significant digits: enough to round-trip any double. */
std::string FormatDouble(double Value);
bool ParseInt(const std::string& Text, int64& Out);
bool ParseUInt(const std::string& Text, uint64& Out);
bool ParseDouble(const std::string& Text, double& Out);
/** Accepts true/false, 1/0, yes/no, on/off (case-insensitive). */
bool ParseBool(const std::string& Text, bool& Out);
/** Wraps in double quotes and escapes \, ", newline, carriage return and tab. */
std::string Quote(const std::string& In);
/** Reverse of Quote. In must start and end with a double quote. */
bool Unquote(const std::string& In, std::string& Out);
/** "(inner)" -> "inner". The outer parentheses must match each other. */
bool StripParens(const std::string& Text, std::string& Inner);
/** Splits on commas that are outside (), and outside quotes. Blank text gives zero parts. */
bool SplitTopLevel(const std::string& Text, std::vector<std::string>& OutParts);
/** "Key=Value" -> Key and Value (both trimmed). Splits at the first '='. */
bool SplitKeyValue(const std::string& Part, std::string& Key, std::string& Value);
/** "(X=1,Y=2)" from parallel arrays. bInteger prints whole numbers instead of floats. */
std::string FormatComponents(const char* const* Keys, const double* Values, int32 Count, bool bInteger);
/** Parses "(X=1,Y=2)". Keys are case-insensitive; missing keys keep the value already in Values. */
bool ParseComponents(const std::string& Text, const char* const* Keys, double* Values, int32 Count);
}  // namespace LSG::ReflectionText

/**
 * Describes one member of a struct or class: name, type, byte offset and flags.
 * A property does not own any data; every operation takes a pointer to the owning
 * struct instance ("container") or, in the *Value* functions, to the member itself.
 * Not thread-safe to modify; reading is safe once registration is finished.
 */
class FProperty {
public:
    FProperty(LName InName, EPropertyType InType, int32 InOffset, int32 InSize, int32 InAlignment,
              EPropertyFlags InFlags)
        : Name(InName),
          Type(InType),
          Offset(InOffset),
          Size(InSize),
          Alignment(InAlignment),
          Flags(InFlags) {}
    virtual ~FProperty() = default;
    FProperty(const FProperty&) = delete;
    FProperty& operator=(const FProperty&) = delete;

    LName GetName() const { return Name; }
    EPropertyType GetType() const { return Type; }
    int32 GetOffset() const { return Offset; }
    int32 GetSize() const { return Size; }
    int32 GetAlignment() const { return Alignment; }
    EPropertyFlags GetFlags() const { return Flags; }
    bool HasAnyFlags(EPropertyFlags InFlags) const {
        return static_cast<uint32>(Flags & InFlags) != 0;
    }
    void SetFlags(EPropertyFlags InFlags) { Flags = Flags | InFlags; }
    void ClearFlags(EPropertyFlags InFlags) { Flags = Flags & ~InFlags; }

    /** Struct that owns this property; null for inner element properties of arrays. */
    const LStruct* GetOwnerStruct() const { return Owner; }

    void* ContainerPtrToValuePtr(void* Container) const {
        return static_cast<uint8*>(Container) + Offset;
    }
    const void* ContainerPtrToValuePtr(const void* Container) const {
        return static_cast<const uint8*>(Container) + Offset;
    }

    /** Free-form key/value metadata (Category, Tooltip, ClampMin, ...). Setting a key replaces it. */
    void SetMetaData(LName Key, const LString& Value);
    bool HasMetaData(LName Key) const;
    /** Empty string when the key does not exist. */
    LString GetMetaData(LName Key) const;
    const std::vector<std::pair<LName, LString>>& GetAllMetaData() const { return MetaData; }

    /** Details hints; metadata does not constrain assignment or serialization. */
    LString GetCategory() const;
    LString GetDisplayName() const;
    LString GetTooltip() const;
    /** VisibleAnywhere wins if contradictory edit/visibility flags are present. */
    bool IsEditable() const {
        return HasAnyFlags(EPropertyFlags::EditAnywhere) && !HasAnyFlags(EPropertyFlags::VisibleAnywhere);
    }
    /** Finite locale-independent bounds. False leaves OutValue untouched. */
    bool GetClampMin(double& OutValue) const;
    bool GetClampMax(double& OutValue) const;

    // ----- Container based helpers (the container is the struct instance) -----

    LString ExportText(const void* Container) const {
        const std::string Text = ValueToText(ContainerPtrToValuePtr(Container));
        return LString(Text.c_str());
    }
    /** Parses Text into the member. On failure the member keeps its old value. */
    bool ImportText(void* Container, const LString& Text,
                    const FPropertyTextContext& Context = FPropertyTextContext()) const {
        return ValueFromText(ContainerPtrToValuePtr(Container),
                             LSG::ReflectionText::Trim(std::string(*Text)), Context);
    }
    void CopyFromContainer(void* DstContainer, const void* SrcContainer) const {
        CopyValuePtr(ContainerPtrToValuePtr(DstContainer), ContainerPtrToValuePtr(SrcContainer));
    }
    bool IdenticalInContainers(const void* A, const void* B) const {
        return ValuesIdentical(ContainerPtrToValuePtr(A), ContainerPtrToValuePtr(B));
    }

    // ----- Value based operations (the pointer is the member itself) -----

    using FReferenceVisitor = std::function<void(LObject*)>;
    /** Visits non-null strong object references stored in this value. Scalars have none. */
    virtual void VisitObjectReferences(const void*, const FReferenceVisitor&) const {}

    /** Stable wire type, including the element/struct/enum/class identity where applicable. */
    virtual LString GetBinaryTypeName() const { return GetPropertyTypeName(Type); }
    virtual bool WriteBinary(FBinaryWriter& Writer, const void* Value) const = 0;
    virtual bool ReadBinary(FBinaryReader& Reader, void* Value) const = 0;

    virtual std::string ValueToText(const void* ValuePtr) const = 0;
    virtual bool ValueFromText(void* ValuePtr, const std::string& Text,
                               const FPropertyTextContext& Context) const = 0;
    virtual void CopyValuePtr(void* Dest, const void* Src) const = 0;
    virtual bool ValuesIdentical(const void* A, const void* B) const = 0;
    /** Constructs a default value in raw memory. */
    virtual void InitializeValue(void* ValuePtr) const = 0;
    /** Destroys a value (runs destructors) but does not free the memory. */
    virtual void DestroyValue(void* ValuePtr) const = 0;

private:
    friend class LStruct;

    LName Name;
    EPropertyType Type;
    int32 Offset;
    int32 Size;
    int32 Alignment;
    EPropertyFlags Flags;
    const LStruct* Owner = nullptr;
    std::vector<std::pair<LName, LString>> MetaData;
};

/** Maps a C++ type to its property type and text form. Specialized below. */
template <typename T>
struct TPropertyTraits;

/** Property type for a built-in integer type, picked by size and signedness. */
template <typename T>
constexpr EPropertyType IntegralPropertyType() {
    if constexpr (std::is_signed_v<T>) {
        if constexpr (sizeof(T) == 1) {
            return EPropertyType::Int8;
        } else if constexpr (sizeof(T) == 2) {
            return EPropertyType::Int16;
        } else if constexpr (sizeof(T) == 4) {
            return EPropertyType::Int32;
        } else {
            return EPropertyType::Int64;
        }
    } else {
        if constexpr (sizeof(T) == 1) {
            return EPropertyType::UInt8;
        } else if constexpr (sizeof(T) == 2) {
            return EPropertyType::UInt16;
        } else if constexpr (sizeof(T) == 4) {
            return EPropertyType::UInt32;
        } else {
            return EPropertyType::UInt64;
        }
    }
}

template <typename T>
    requires(std::is_integral_v<T> && !std::is_same_v<T, bool>)
struct TPropertyTraits<T> {
    static constexpr EPropertyType Type = IntegralPropertyType<T>();

    static std::string ToText(const T& Value) {
        if constexpr (std::is_signed_v<T>) {
            return LSG::ReflectionText::FormatInt(static_cast<int64>(Value));
        } else {
            return LSG::ReflectionText::FormatUInt(static_cast<uint64>(Value));
        }
    }

    static bool FromText(const std::string& Text, T& Out) {
        if constexpr (std::is_signed_v<T>) {
            int64 Parsed = 0;
            if (!LSG::ReflectionText::ParseInt(Text, Parsed)) {
                return false;
            }
            if (Parsed < static_cast<int64>(std::numeric_limits<T>::min()) ||
                Parsed > static_cast<int64>(std::numeric_limits<T>::max())) {
                return false;
            }
            Out = static_cast<T>(Parsed);
            return true;
        } else {
            uint64 Parsed = 0;
            if (!LSG::ReflectionText::ParseUInt(Text, Parsed)) {
                return false;
            }
            if (Parsed > static_cast<uint64>(std::numeric_limits<T>::max())) {
                return false;
            }
            Out = static_cast<T>(Parsed);
            return true;
        }
    }
};

template <>
struct TPropertyTraits<bool> {
    static constexpr EPropertyType Type = EPropertyType::Bool;
    static std::string ToText(const bool& Value) { return Value ? "True" : "False"; }
    static bool FromText(const std::string& Text, bool& Out) {
        return LSG::ReflectionText::ParseBool(Text, Out);
    }
};

template <>
struct TPropertyTraits<float> {
    static constexpr EPropertyType Type = EPropertyType::Float;
    static std::string ToText(const float& Value) { return LSG::ReflectionText::FormatFloat(Value); }
    static bool FromText(const std::string& Text, float& Out) {
        double Parsed = 0.0;
        if (!LSG::ReflectionText::ParseDouble(Text, Parsed)) {
            return false;
        }
        Out = static_cast<float>(Parsed);
        return true;
    }
};

template <>
struct TPropertyTraits<double> {
    static constexpr EPropertyType Type = EPropertyType::Double;
    static std::string ToText(const double& Value) { return LSG::ReflectionText::FormatDouble(Value); }
    static bool FromText(const std::string& Text, double& Out) {
        return LSG::ReflectionText::ParseDouble(Text, Out);
    }
};

template <>
struct TPropertyTraits<LString> {
    static constexpr EPropertyType Type = EPropertyType::String;
    static std::string ToText(const LString& Value) {
        return LSG::ReflectionText::Quote(std::string(*Value));
    }
    static bool FromText(const std::string& Text, LString& Out) {
        std::string Raw;
        if (!Text.empty() && Text[0] == '"') {
            if (!LSG::ReflectionText::Unquote(Text, Raw)) {
                return false;
            }
        } else {
            Raw = Text;
        }
        Out = LString(Raw.c_str());
        return true;
    }
};

template <>
struct TPropertyTraits<LName> {
    static constexpr EPropertyType Type = EPropertyType::Name;
    static std::string ToText(const LName& Value) {
        return LSG::ReflectionText::Quote(std::string(*Value.ToString()));
    }
    static bool FromText(const std::string& Text, LName& Out) {
        std::string Raw;
        if (!Text.empty() && Text[0] == '"') {
            if (!LSG::ReflectionText::Unquote(Text, Raw)) {
                return false;
            }
        } else {
            Raw = Text;
        }
        Out = LName(Raw.c_str());
        return true;
    }
};

template <>
struct TPropertyTraits<FVector> {
    static constexpr EPropertyType Type = EPropertyType::Vector;
    static std::string ToText(const FVector& Value) {
        static const char* const Keys[] = {"X", "Y", "Z"};
        const double Values[3] = {Value.X, Value.Y, Value.Z};
        return LSG::ReflectionText::FormatComponents(Keys, Values, 3, false);
    }
    static bool FromText(const std::string& Text, FVector& Out) {
        static const char* const Keys[] = {"X", "Y", "Z"};
        double Values[3] = {Out.X, Out.Y, Out.Z};
        if (!LSG::ReflectionText::ParseComponents(Text, Keys, Values, 3)) {
            return false;
        }
        Out.X = static_cast<float>(Values[0]);
        Out.Y = static_cast<float>(Values[1]);
        Out.Z = static_cast<float>(Values[2]);
        return true;
    }
};

template <>
struct TPropertyTraits<FVector2D> {
    static constexpr EPropertyType Type = EPropertyType::Vector2D;
    static std::string ToText(const FVector2D& Value) {
        static const char* const Keys[] = {"X", "Y"};
        const double Values[2] = {Value.X, Value.Y};
        return LSG::ReflectionText::FormatComponents(Keys, Values, 2, false);
    }
    static bool FromText(const std::string& Text, FVector2D& Out) {
        static const char* const Keys[] = {"X", "Y"};
        double Values[2] = {Out.X, Out.Y};
        if (!LSG::ReflectionText::ParseComponents(Text, Keys, Values, 2)) {
            return false;
        }
        Out.X = static_cast<float>(Values[0]);
        Out.Y = static_cast<float>(Values[1]);
        return true;
    }
};

template <>
struct TPropertyTraits<FRotator> {
    static constexpr EPropertyType Type = EPropertyType::Rotator;
    static std::string ToText(const FRotator& Value) {
        static const char* const Keys[] = {"Pitch", "Yaw", "Roll"};
        const double Values[3] = {Value.Pitch, Value.Yaw, Value.Roll};
        return LSG::ReflectionText::FormatComponents(Keys, Values, 3, false);
    }
    static bool FromText(const std::string& Text, FRotator& Out) {
        static const char* const Keys[] = {"Pitch", "Yaw", "Roll"};
        double Values[3] = {Out.Pitch, Out.Yaw, Out.Roll};
        if (!LSG::ReflectionText::ParseComponents(Text, Keys, Values, 3)) {
            return false;
        }
        Out.Pitch = static_cast<float>(Values[0]);
        Out.Yaw = static_cast<float>(Values[1]);
        Out.Roll = static_cast<float>(Values[2]);
        return true;
    }
};

template <>
struct TPropertyTraits<FQuat> {
    static constexpr EPropertyType Type = EPropertyType::Quat;
    static std::string ToText(const FQuat& Value) {
        static const char* const Keys[] = {"X", "Y", "Z", "W"};
        const double Values[4] = {Value.X, Value.Y, Value.Z, Value.W};
        return LSG::ReflectionText::FormatComponents(Keys, Values, 4, false);
    }
    static bool FromText(const std::string& Text, FQuat& Out) {
        static const char* const Keys[] = {"X", "Y", "Z", "W"};
        double Values[4] = {Out.X, Out.Y, Out.Z, Out.W};
        if (!LSG::ReflectionText::ParseComponents(Text, Keys, Values, 4)) {
            return false;
        }
        Out.X = static_cast<float>(Values[0]);
        Out.Y = static_cast<float>(Values[1]);
        Out.Z = static_cast<float>(Values[2]);
        Out.W = static_cast<float>(Values[3]);
        return true;
    }
};

template <>
struct TPropertyTraits<FLinearColor> {
    static constexpr EPropertyType Type = EPropertyType::LinearColor;
    static std::string ToText(const FLinearColor& Value) {
        static const char* const Keys[] = {"R", "G", "B", "A"};
        const double Values[4] = {Value.R, Value.G, Value.B, Value.A};
        return LSG::ReflectionText::FormatComponents(Keys, Values, 4, false);
    }
    static bool FromText(const std::string& Text, FLinearColor& Out) {
        static const char* const Keys[] = {"R", "G", "B", "A"};
        double Values[4] = {Out.R, Out.G, Out.B, Out.A};
        if (!LSG::ReflectionText::ParseComponents(Text, Keys, Values, 4)) {
            return false;
        }
        Out.R = static_cast<float>(Values[0]);
        Out.G = static_cast<float>(Values[1]);
        Out.B = static_cast<float>(Values[2]);
        Out.A = static_cast<float>(Values[3]);
        return true;
    }
};

template <>
struct TPropertyTraits<FColor> {
    static constexpr EPropertyType Type = EPropertyType::Color;
    static std::string ToText(const FColor& Value) {
        static const char* const Keys[] = {"R", "G", "B", "A"};
        const double Values[4] = {static_cast<double>(Value.R), static_cast<double>(Value.G),
                                  static_cast<double>(Value.B), static_cast<double>(Value.A)};
        return LSG::ReflectionText::FormatComponents(Keys, Values, 4, true);
    }
    static bool FromText(const std::string& Text, FColor& Out) {
        static const char* const Keys[] = {"R", "G", "B", "A"};
        double Values[4] = {static_cast<double>(Out.R), static_cast<double>(Out.G),
                            static_cast<double>(Out.B), static_cast<double>(Out.A)};
        if (!LSG::ReflectionText::ParseComponents(Text, Keys, Values, 4)) {
            return false;
        }
        for (int32 i = 0; i < 4; ++i) {
            if (Values[i] < 0.0 || Values[i] > 255.0 || Values[i] != std::floor(Values[i])) {
                return false;
            }
        }
        Out.R = static_cast<uint8>(Values[0]);
        Out.G = static_cast<uint8>(Values[1]);
        Out.B = static_cast<uint8>(Values[2]);
        Out.A = static_cast<uint8>(Values[3]);
        return true;
    }
};

/** Property for any type that has a TPropertyTraits (numbers, bool, string, name, math types). */
template <typename T>
class TValueProperty final : public FProperty {
public:
    TValueProperty(LName InName, int32 InOffset, EPropertyFlags InFlags)
        : FProperty(InName, TPropertyTraits<T>::Type, InOffset, static_cast<int32>(sizeof(T)),
                    static_cast<int32>(alignof(T)), InFlags) {}

    bool WriteBinary(FBinaryWriter& Writer, const void* Value) const override {
        return Writer.Write(*static_cast<const T*>(Value));
    }
    bool ReadBinary(FBinaryReader& Reader, void* Value) const override {
        return Reader.Read(*static_cast<T*>(Value));
    }

    const T& GetValue(const void* Container) const {
        return *static_cast<const T*>(ContainerPtrToValuePtr(Container));
    }
    void SetValue(void* Container, const T& Value) const {
        *static_cast<T*>(ContainerPtrToValuePtr(Container)) = Value;
    }

    std::string ValueToText(const void* ValuePtr) const override {
        return TPropertyTraits<T>::ToText(*static_cast<const T*>(ValuePtr));
    }
    bool ValueFromText(void* ValuePtr, const std::string& Text,
                       const FPropertyTextContext&) const override {
        T Parsed = *static_cast<const T*>(ValuePtr);
        if (!TPropertyTraits<T>::FromText(LSG::ReflectionText::Trim(Text), Parsed)) {
            return false;
        }
        *static_cast<T*>(ValuePtr) = std::move(Parsed);
        return true;
    }
    void CopyValuePtr(void* Dest, const void* Src) const override {
        *static_cast<T*>(Dest) = *static_cast<const T*>(Src);
    }
    bool ValuesIdentical(const void* A, const void* B) const override {
        return *static_cast<const T*>(A) == *static_cast<const T*>(B);
    }
    void InitializeValue(void* ValuePtr) const override { ::new (ValuePtr) T(); }
    void DestroyValue(void* ValuePtr) const override { static_cast<T*>(ValuePtr)->~T(); }
};

/**
 * Enum stored as an integer of 1, 2, 4 or 8 bytes. The text form is the entry name
 * (or "A|B" for flag enums). Enum values above INT64_MAX are not supported.
 */
class FEnumProperty final : public FProperty {
public:
    FEnumProperty(LName InName, int32 InOffset, int32 InUnderlyingSize, bool bInUnderlyingSigned,
                  const LEnum* InEnum, EPropertyFlags InFlags);

    LString GetBinaryTypeName() const override;
    bool WriteBinary(FBinaryWriter& Writer, const void* Value) const override;
    bool ReadBinary(FBinaryReader& Reader, void* Value) const override;

    const LEnum* GetEnum() const { return Enum; }
    bool IsUnderlyingSigned() const { return bUnderlyingSigned; }
    /** True when Value fits the underlying integer type. */
    bool IsValueRepresentable(int64 Value) const;
    int64 ReadValue(const void* ValuePtr) const;
    /** Truncates silently when the value does not fit; check IsValueRepresentable first. */
    void WriteValue(void* ValuePtr, int64 Value) const;
    int64 GetEnumValue(const void* Container) const { return ReadValue(ContainerPtrToValuePtr(Container)); }
    void SetEnumValue(void* Container, int64 Value) const {
        WriteValue(ContainerPtrToValuePtr(Container), Value);
    }

    std::string ValueToText(const void* ValuePtr) const override;
    bool ValueFromText(void* ValuePtr, const std::string& Text,
                       const FPropertyTextContext& Context) const override;
    void CopyValuePtr(void* Dest, const void* Src) const override;
    bool ValuesIdentical(const void* A, const void* B) const override;
    void InitializeValue(void* ValuePtr) const override;
    void DestroyValue(void*) const override {}

private:
    const LEnum* Enum;
    bool bUnderlyingSigned;
};

/** A struct stored inline. Text form: (Prop=Value,Prop2=Value2). */
class FStructProperty final : public FProperty {
public:
    FStructProperty(LName InName, int32 InOffset, const LStruct* InStruct, EPropertyFlags InFlags);

    LString GetBinaryTypeName() const override;
    bool WriteBinary(FBinaryWriter& Writer, const void* Value) const override;
    bool ReadBinary(FBinaryReader& Reader, void* Value) const override;

    const LStruct* GetStruct() const { return Struct; }
    void VisitObjectReferences(const void* Value, const FReferenceVisitor& Visit) const override;

    std::string ValueToText(const void* ValuePtr) const override;
    bool ValueFromText(void* ValuePtr, const std::string& Text,
                       const FPropertyTextContext& Context) const override;
    void CopyValuePtr(void* Dest, const void* Src) const override;
    bool ValuesIdentical(const void* A, const void* B) const override;
    void InitializeValue(void* ValuePtr) const override;
    void DestroyValue(void* ValuePtr) const override;

private:
    const LStruct* Struct;
};

/**
 * A raw, non-owning LObject* reference. Text form is the object path, or None.
 * Importing a text path needs FPropertyTextContext::Registry. Binary references use graph-local
 * IDs and enforce the property class; text import retains its original permissive behaviour.
 */
class FObjectProperty final : public FProperty {
public:
    FObjectProperty(LName InName, int32 InOffset, const LClass* InPropertyClass, EPropertyFlags InFlags)
        : FProperty(InName, EPropertyType::Object, InOffset, static_cast<int32>(sizeof(void*)),
                    static_cast<int32>(alignof(void*)), InFlags),
          PropertyClass(InPropertyClass) {}

    using FClassResolver = const LClass* (*)();
    FObjectProperty(LName Name, int32 Offset, EPropertyFlags Flags, FClassResolver Resolver)
        : FObjectProperty(Name, Offset, nullptr, Flags) { ResolveClass = Resolver; }

    LString GetBinaryTypeName() const override;
    bool WriteBinary(FBinaryWriter& Writer, const void* Value) const override;
    bool ReadBinary(FBinaryReader& Reader, void* Value) const override;

    const LClass* GetPropertyClass() const { return ResolveClass ? ResolveClass() : PropertyClass; }
    void VisitObjectReferences(const void* Value, const FReferenceVisitor& Visit) const override {
        if (LObject* Target = *static_cast<LObject* const*>(Value)) {
            Visit(Target);
        }
    }
    LObject* GetObjectValue(const void* Container) const {
        return *static_cast<LObject* const*>(ContainerPtrToValuePtr(Container));
    }
    void SetObjectValue(void* Container, LObject* Object) const {
        *static_cast<LObject**>(ContainerPtrToValuePtr(Container)) = Object;
    }

    std::string ValueToText(const void* ValuePtr) const override;
    bool ValueFromText(void* ValuePtr, const std::string& Text,
                       const FPropertyTextContext& Context) const override;
    void CopyValuePtr(void* Dest, const void* Src) const override;
    bool ValuesIdentical(const void* A, const void* B) const override;
    void InitializeValue(void* ValuePtr) const override;
    void DestroyValue(void*) const override {}

private:
    const LClass* PropertyClass;
    FClassResolver ResolveClass = nullptr;
};

/** TArray<T> member. Elements are described by an inner property (its offset is ignored). */
template <typename T>
class TArrayProperty final : public FProperty {
public:
    TArrayProperty(LName InName, int32 InOffset, TUniquePtr<FProperty> InInner, EPropertyFlags InFlags)
        : FProperty(InName, EPropertyType::Array, InOffset, static_cast<int32>(sizeof(TArray<T>)),
                    static_cast<int32>(alignof(TArray<T>)), InFlags),
          Inner(std::move(InInner)) {}

    LString GetBinaryTypeName() const override { return "Array<" + Inner->GetBinaryTypeName() + ">"; }
    bool WriteBinary(FBinaryWriter& Writer, const void* Value) const override {
        const auto& Array = *static_cast<const TArray<T>*>(Value);
        const uint32 Count = static_cast<uint32>(Array.Num());
        if (Count > Writer.GetContext().Limits.MaxArrayElements) { return Writer.Fail("Archive array limit exceeded"); }
        if (!Writer.Write(Count)) { return false; }
        for (const T& Element : Array) {
            FBinaryWriter Item(Writer.GetContext(), Writer.GetDepth() + 1);
            if (!Item.IsOk() || !Inner->WriteBinary(Item, &Element) || !Writer.WriteBlock(Item)) { return false; }
        }
        return true;
    }
    bool ReadBinary(FBinaryReader& Reader, void* Value) const override {
        uint32 Count = 0;
        if (!Reader.Read(Count)) { return false; }
        if (Count > Reader.GetContext().Limits.MaxArrayElements ||
            Count > static_cast<uint32>(std::numeric_limits<int32>::max()) || Count > Reader.Remaining() / 4) {
            return Reader.Fail("Invalid archive array count");
        }
        if (!Reader.GetContext().Allocate(static_cast<uint64>(Count) * sizeof(T))) { return false; }
        TArray<T> Parsed;
        Parsed.Reserve(static_cast<int32>(Count));
        for (uint32 Index = 0; Index < Count; ++Index) {
            std::span<const uint8> Payload;
            if (!Reader.ReadBlock(Payload)) { return false; }
            FBinaryReader Item(Reader.GetContext(), Payload, Reader.GetDepth() + 1);
            if (!Item.IsOk() || !Inner->ReadBinary(Item, &Parsed.Emplace())) { return false; }
            if (!Item.AtEnd()) { return Reader.Fail("Trailing bytes in archive array element"); }
        }
        *static_cast<TArray<T>*>(Value) = std::move(Parsed);
        return true;
    }

    const FProperty* GetInner() const { return Inner.get(); }
    void VisitObjectReferences(const void* Value, const FReferenceVisitor& Visit) const override {
        const auto& Array = *static_cast<const TArray<T>*>(Value);
        for (int32 Index = 0; Index < Array.Num(); ++Index) {
            Inner->VisitObjectReferences(&Array[Index], Visit);
        }
    }
    int32 GetNum(const void* Container) const {
        return static_cast<const TArray<T>*>(ContainerPtrToValuePtr(Container))->Num();
    }

    std::string ValueToText(const void* ValuePtr) const override {
        const TArray<T>& Array = *static_cast<const TArray<T>*>(ValuePtr);
        std::string Out = "(";
        for (int32 i = 0; i < Array.Num(); ++i) {
            if (i > 0) {
                Out += ",";
            }
            Out += Inner->ValueToText(&Array[i]);
        }
        Out += ")";
        return Out;
    }

    bool ValueFromText(void* ValuePtr, const std::string& Text,
                       const FPropertyTextContext& Context) const override {
        std::string Content;
        std::vector<std::string> Parts;
        if (!LSG::ReflectionText::StripParens(Text, Content) ||
            !LSG::ReflectionText::SplitTopLevel(Content, Parts)) {
            return false;
        }
        TArray<T> Parsed;
        for (const std::string& Part : Parts) {
            T& Element = Parsed.Emplace();
            if (!Inner->ValueFromText(&Element, Part, Context)) {
                return false;
            }
        }
        *static_cast<TArray<T>*>(ValuePtr) = std::move(Parsed);
        return true;
    }

    void CopyValuePtr(void* Dest, const void* Src) const override {
        *static_cast<TArray<T>*>(Dest) = *static_cast<const TArray<T>*>(Src);
    }

    bool ValuesIdentical(const void* A, const void* B) const override {
        const TArray<T>& ArrayA = *static_cast<const TArray<T>*>(A);
        const TArray<T>& ArrayB = *static_cast<const TArray<T>*>(B);
        if (ArrayA.Num() != ArrayB.Num()) {
            return false;
        }
        for (int32 i = 0; i < ArrayA.Num(); ++i) {
            if (!Inner->ValuesIdentical(&ArrayA[i], &ArrayB[i])) {
                return false;
            }
        }
        return true;
    }

    void InitializeValue(void* ValuePtr) const override { ::new (ValuePtr) TArray<T>(); }
    void DestroyValue(void* ValuePtr) const override {
        using FArrayType = TArray<T>;
        static_cast<FArrayType*>(ValuePtr)->~FArrayType();
    }

private:
    TUniquePtr<FProperty> Inner;
};
