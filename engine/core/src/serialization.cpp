#include "lsg/core/serialization.hpp"

#include <algorithm>
#include <cstring>
#include <limits>

namespace lsg::core {
namespace {
constexpr std::byte magic[]{std::byte{'L'}, std::byte{'S'}, std::byte{'G'}, std::byte{'1'}};
constexpr std::size_t header_size = 4 + 4 + 2 + 2;
constexpr std::size_t max_name_bytes = 255;

void append_u16(std::vector<std::byte>& out, std::uint16_t value) {
    out.push_back(static_cast<std::byte>(value & 0xffU));
    out.push_back(static_cast<std::byte>((value >> 8U) & 0xffU));
}
void append_u32(std::vector<std::byte>& out, std::uint32_t value) {
    for (unsigned shift = 0; shift < 32; shift += 8)
        out.push_back(static_cast<std::byte>((value >> shift) & 0xffU));
}
std::uint16_t read_u16(const std::byte* p) noexcept {
    return static_cast<std::uint16_t>(std::to_integer<unsigned>(p[0]) |
        (std::to_integer<unsigned>(p[1]) << 8U));
}
std::uint32_t read_u32(const std::byte* p) noexcept {
    return std::to_integer<std::uint32_t>(p[0]) |
        (std::to_integer<std::uint32_t>(p[1]) << 8U) |
        (std::to_integer<std::uint32_t>(p[2]) << 16U) |
        (std::to_integer<std::uint32_t>(p[3]) << 24U);
}
bool valid_kind(ValueKind kind) noexcept {
    return static_cast<unsigned>(kind) <= static_cast<unsigned>(ValueKind::text);
}
} // namespace

SerializationError encode_document(const DocumentView& doc, std::size_t max_bytes,
                                   std::vector<std::byte>& output) {
    if (doc.type_name.empty() || doc.type_name.size() > max_name_bytes ||
        doc.fields.size() > std::numeric_limits<std::uint16_t>::max() ||
        doc.version == 0) return SerializationError::invalid_document;
    std::size_t required = header_size + doc.type_name.size();
    for (std::size_t i = 0; i < doc.fields.size(); ++i) {
        const auto& f = doc.fields[i];
        if (f.name.empty() || f.name.size() > max_name_bytes || !valid_kind(f.kind) ||
            f.bytes.size() > std::numeric_limits<std::uint32_t>::max())
            return SerializationError::invalid_document;
        for (std::size_t j = 0; j < i; ++j)
            if (doc.fields[j].name == f.name) return SerializationError::duplicate_field;
        constexpr std::size_t overhead = 1 + 1 + 4;
        if (required > max_bytes || overhead + f.name.size() > max_bytes - required ||
            f.bytes.size() > max_bytes - required - overhead - f.name.size())
            return SerializationError::buffer_limit;
        required += overhead + f.name.size() + f.bytes.size();
    }
    if (required > max_bytes) return SerializationError::buffer_limit;
    output.clear();
    output.reserve(required);
    output.insert(output.end(), std::begin(magic), std::end(magic));
    append_u32(output, doc.version);
    append_u16(output, static_cast<std::uint16_t>(doc.type_name.size()));
    append_u16(output, static_cast<std::uint16_t>(doc.fields.size()));
    for (char c : doc.type_name) output.push_back(static_cast<std::byte>(c));
    for (const auto& f : doc.fields) {
        output.push_back(static_cast<std::byte>(f.kind));
        output.push_back(static_cast<std::byte>(f.name.size()));
        append_u32(output, static_cast<std::uint32_t>(f.bytes.size()));
        for (char c : f.name) output.push_back(static_cast<std::byte>(c));
        output.insert(output.end(), f.bytes.begin(), f.bytes.end());
    }
    return SerializationError::none;
}

SerializationError decode_document(std::span<const std::byte> input,
                                   std::size_t max_bytes, std::size_t max_fields,
                                   std::vector<FieldView>& fields,
                                   std::string_view& type_name, std::uint32_t& version) {
    fields.clear(); type_name = {}; version = 0;
    if (input.size() > max_bytes) return SerializationError::buffer_limit;
    if (input.size() < header_size || !std::equal(std::begin(magic), std::end(magic), input.begin()))
        return SerializationError::invalid_document;
    version = read_u32(input.data() + 4);
    const auto type_len = read_u16(input.data() + 8);
    const auto count = read_u16(input.data() + 10);
    if (version == 0 || type_len == 0 || type_len > max_name_bytes)
        return SerializationError::invalid_document;
    if (count > max_fields) return SerializationError::buffer_limit;
    std::size_t cursor = header_size;
    if (type_len > input.size() - cursor) return SerializationError::invalid_document;
    type_name = {reinterpret_cast<const char*>(input.data() + cursor), type_len};
    cursor += type_len;
    fields.reserve(count);
    for (std::uint16_t i = 0; i < count; ++i) {
        if (input.size() - cursor < 6) { fields.clear(); return SerializationError::invalid_document; }
        const auto kind = static_cast<ValueKind>(std::to_integer<unsigned>(input[cursor]));
        const auto name_len = std::to_integer<unsigned>(input[cursor + 1]);
        const auto value_len = read_u32(input.data() + cursor + 2);
        cursor += 6;
        if (!valid_kind(kind) || name_len == 0 || name_len > max_name_bytes ||
            name_len > input.size() - cursor || value_len > input.size() - cursor - name_len) {
            fields.clear(); return SerializationError::invalid_document;
        }
        const std::string_view name(reinterpret_cast<const char*>(input.data() + cursor), name_len);
        for (const auto& previous : fields) if (previous.name == name) {
            fields.clear(); return SerializationError::duplicate_field;
        }
        cursor += name_len;
        fields.push_back({name, kind, input.subspan(cursor, value_len)});
        cursor += value_len;
    }
    if (cursor != input.size()) { fields.clear(); return SerializationError::invalid_document; }
    return SerializationError::none;
}

SerializationError validate_document(const TypeDescriptor& descriptor,
                                     std::uint32_t document_version,
                                     std::span<const FieldView> fields) noexcept {
    if (document_version == 0 || document_version > descriptor.version)
        return SerializationError::unsupported_version;
    for (std::size_t i = 0; i < descriptor.properties.size(); ++i) {
        const auto& property = descriptor.properties[i];
        if (property.since_version == 0 || property.since_version > descriptor.version)
            return SerializationError::invalid_document;
        for (std::size_t j = 0; j < i; ++j)
            if (descriptor.properties[j].name == property.name)
                return SerializationError::duplicate_field;
        const auto found = std::find_if(fields.begin(), fields.end(), [&](const FieldView& field) {
            return field.name == property.name;
        });
        if (property.since_version <= document_version && found == fields.end())
            return SerializationError::missing_field;
        if (found != fields.end() && static_cast<std::uint8_t>(found->kind) !=
            static_cast<std::uint8_t>(property.kind)) return SerializationError::wrong_kind;
    }
    for (const auto& field : fields) {
        const auto found = std::find_if(descriptor.properties.begin(), descriptor.properties.end(),
            [&](const PropertyDescriptor& property) { return property.name == field.name; });
        if (found == descriptor.properties.end()) return SerializationError::invalid_document;
    }
    return SerializationError::none;
}

} // namespace lsg::core
