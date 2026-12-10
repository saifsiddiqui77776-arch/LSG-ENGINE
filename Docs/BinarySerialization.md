# Binary serialization (Phase 4.6)

`FBinaryObjectArchive` saves the persistent objects in one `FObjectRegistry`, including their
reflected properties, most-derived class, GUID, name and local outer. `LPackage` has its own
class descriptor so package identity survives loading. Loading builds a temporary registry,
creates all objects, resolves references, validates every payload, then transfers ownership
into the destination. Object addresses stay fixed during that transfer. Existing destination
objects survive both success and failure; a path or GUID conflict fails the entire load.

## Usage

```cpp
#include "Serialization/ObjectArchive.h"

// First call the generated registration function for every module used by the file.
LString Error;
TArray<uint8> Bytes;
if (!FBinaryObjectArchive::Save(SourceRegistry, Bytes, Error)) {
    // Report Error through the caller's logging/UI policy.
}
if (FBinaryObjectArchive::Load(Bytes, DestinationRegistry, Error)) {
    // Root the objects the application wants to keep before running the next GC cycle.
}

// Disk wrappers use the same format; SaveFile uses FPlatformFile's atomic replacement.
const bool bSaved = FBinaryObjectArchive::SaveFile(Path, SourceRegistry, Error);
const bool bLoaded = FBinaryObjectArchive::LoadFile(Path, DestinationRegistry, Error);
```

Run on the game thread at a safe point. Keep the registry, reflected fields, flags and class
descriptors stable for the whole operation. Saving does not change the source. Loading cancels
pending destination GC only when committing a valid graph. Destructors in a discarded staging
registry follow the normal registry rule: do not reenter the registry or dereference garbage.

Memory saves leave `OutData` untouched on failure. Every API returns a boolean and an error
string; success clears a previous error. No exceptions or RTTI are used. `Load` also accepts a
byte span and, for tools, an explicit reflection registry. The class factory must return an
object whose `GetClass()` matches the selected descriptor.

## Stored values and lifetime

Supported properties are bool, all signed/unsigned integer widths, float/double, UTF-8 `LString`,
`LName`, vector/vector2D, rotator, quaternion, byte/linear color, enum, inline struct, object
pointer and nested `TArray`. Inherited fields are included. Integers have fixed widths; float
and double preserve their IEEE bit patterns, including signed zero and NaN payloads. Strings
preserve embedded NUL bytes. Names cannot contain NUL; name spelling is stored instead of the
process-local intern index. Enum payloads use signed 64-bit values and must fit their current
underlying type; as in reflection, unsigned enum values above `INT64_MAX` are unsupported.

Only `Public`, `Standalone` and `Transactional` object flags are stored. `Rooted` is runtime
state: root loaded objects before the next collection. Objects marked `Transient`, `PendingKill`
or `ClassDefaultObject`, plus their descendants, are omitted. `Transient` properties are omitted
recursively and retain current defaults on load, even if an old file contains such a field.

Object pointers use graph-local IDs, with zero for null. Shared links, forward references,
self references and cycles retain their identity. The reference class is checked when saving
and loading. A persistent strong reference to an omitted object or an object outside the source
registry fails. Local outers must be included and precede children. Names containing `.` are
rejected because that character separates object path segments. Weak/soft references and maps
do not have reflected property descriptors yet; asset dependencies, redirects and streaming
remain later asset-system work.

## Version 1 wire format

All integer fields are little-endian. There is no native object layout, pointer, padding,
vtable or process-local name index in the format. A string is `uint32 byteLength` followed by
exactly that many bytes. A block is `uint32 byteLength` followed by a bounded payload.

| Section | Fields in order |
| --- | --- |
| Header | `uint32 magic` (`LSGB`), `uint32 version` (1), `uint32 features` (0), `uint32 objectCount` |
| Object record | class-name string, object-name string, GUID (`uint32 A/B/C/D`), `uint32 flags`, `uint32 outerId`, property block |
| Property block | `uint32 fieldCount`, then each field: name string, wire-type string, value block |
| Array value | `uint32 elementCount`, then one value block per element |
| Inline struct | another property block |
| Object value | `uint32 objectId` (1-based record index, or 0 for null) |

Records are written in ascending path order, so local outers precede descendants. Output is
deterministic for an unchanged graph, including a load/save round trip. The same payload format
can be used with either `.lasset` or `.lmap`; richer package headers/cooking belong to later phases.

Wire types identify built-in types by name and include descriptor names for enums, structs
and object classes, recursively for arrays. Field order may change. Unknown fields are skipped
using their lengths; missing fields retain class defaults (and constructors for new array
elements). Known fields with incompatible wire types fail. Renames therefore require an explicit
migration later; there is no implicit rename guessing or numeric conversion. Unsupported format
versions/features fail explicitly. Future wire changes must increment the version or define a
supported feature. This initial format does not provide checksums, compression or encryption.

## Validation and limits

`FArchiveLimits` defaults to a 64 MiB archive, 128 MiB of accounted decoded storage, 1 MiB per
string/path, 1M elements per array, 100k objects, 65,536 fields per struct and nesting depth 64.
Adjust these per operation when needed. Allocation accounting covers decoded string bytes,
array element storage, object sizes and record storage; it is not a hard cap on allocator
overhead or memory allocated by native constructors/default objects. Counts must fit the
remaining input before allocation. Nested readers share errors and allocation accounting.
Both property/array nesting and outer depth are bounded. `LoadFile` checks file size before
reading; callers must keep the file stable while reading.

Invalid/truncated lengths, noncanonical booleans, NUL in names, duplicate fields, duplicate
object paths/GUIDs, unsupported classes, bad outer/reference IDs, invalid flags, incompatible
reference classes and trailing bytes fail. The low-level `ReadStruct` may partially update its
instance; use graph `Load` when atomic changes to live objects are required.

`BinaryArchiveTests.cpp` is registered explicitly in the test CMake list. Coverage includes
every current reflected type, cyclic/shared/nested links, package identity, stable GUIDs,
deterministic output, defaults/schema changes, transient filtering, corrupt/truncated input,
reference validation, limits, conflicts, GC integration and disk round trips. Builds/tests run
only in GitHub Actions, through the existing Host tests and Android APK workflows.
