#pragma once

#include "lsg/core/reflection.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace lsg::core {

enum class ValueKind : std::uint8_t { boolean, signed_integer, unsigned_integer, real32, text };

struct FieldView final {
    std::string_view name;
    ValueKind kind;
    std::span<const std::byte> bytes;
};

struct DocumentView final {
    std::string_view type_name;
    std::uint32_t version;
    std::span<const FieldView> fields;
};

enum class SerializationError : std::uint8_t {
    none, invalid_document, unsupported_version, unknown_type, missing_field,
    duplicate_field, wrong_kind, wrong_size, invalid_value, buffer_limit
};

// Explicit little-endian, field-name based format. Decode APIs are bounded by
// caller-provided byte and field limits and reject malformed/ambiguous input.
[[nodiscard]] SerializationError encode_document(
    const DocumentView& document, std::size_t max_bytes,
    std::vector<std::byte>& output);
[[nodiscard]] SerializationError decode_document(
    std::span<const std::byte> input, std::size_t max_bytes,
    std::size_t max_fields, std::vector<FieldView>& fields,
    std::string_view& type_name, std::uint32_t& version);
[[nodiscard]] SerializationError validate_document(
    const TypeDescriptor& descriptor, std::uint32_t document_version,
    std::span<const FieldView> fields) noexcept;

} // namespace lsg::core
