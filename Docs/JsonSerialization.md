# JSON serialization (Phase 4.7)

`FJsonObjectArchive` exports a registry as readable UTF-8 JSON and imports it through the
existing binary archive's schema checks and staged graph loader. Cycles, shared references,
classes, GUIDs, local outers, persistent flags and transient filtering follow the
[binary archive rules](BinarySerialization.md). Call at a game-thread safe point and register
native/generated classes before loading. Loaded objects need roots before the next GC.

```cpp
#include "Serialization/JsonObjectArchive.h"

LString Json, Error;
const bool bSaved = FJsonObjectArchive::Save(SourceRegistry, Json, Error);
const bool bLoaded = bSaved && FJsonObjectArchive::Load(Json, DestinationRegistry, Error);
// Disk wrappers use atomic replacement when saving.
const bool bWritten = FJsonObjectArchive::SaveFile(Path, SourceRegistry, Error);
const bool bRead = FJsonObjectArchive::LoadFile(Path, DestinationRegistry, Error);
```

All operations return a boolean and an error string; success clears the error. Failed saves
preserve the output string/file. Loading validates a complete temporary graph before adding
objects; failed loads preserve destination objects. Path/GUID conflicts fail. The memory load
overload also accepts an explicit `FReflectionRegistry` for tools.

## Version 1 representation

```json
{"format":"LSGJ","version":1,"objects":[
  {"class":"LExample","name":"Node","guid":[1,2,3,4],"flags":0,"outer":0,
   "properties":[
     {"name":"Score","type":"Int32","value":29},
     {"name":"Link","type":"Object:LExample","value":1},
     {"name":"Position","type":"Vector","value":[1,-2,3.5]}
   ]}
]}
```

Objects have implicit 1-based IDs in array order; reference/outer ID zero means no object.
Outers must precede children. GUIDs contain four uint32 components. Fields carry the same type
names as the binary format, including `Enum:Name`, `Struct:Name`, `Object:Class` and
`Array<InnerType>`. Struct values contain another field-record array; array values contain
ordinary JSON values. Enum values are signed 64-bit numbers. Math components follow binary
order: vector XYZ, vector2D XY, rotator Pitch/Yaw/Roll, quaternion XYZW, color RGBA.

Integers are emitted as exact decimal tokens and parsed directly into their declared type,
without conversion through double. Tools editing this JSON must preserve 64-bit integer
tokens (JavaScript `JSON.parse` into `Number` can round large integers). Finite floats use
locale-independent shortest round-trip decimal tokens, including negative zero. Nonfinite
float/double values use strings such as `"bits:7fc00123"`, containing their IEEE bit pattern
in hexadecimal; finite bit strings are rejected. NaN payloads and infinity signs survive.

Strings are valid UTF-8. Quotes, backslashes and control bytes are escaped; embedded NUL in a
string becomes `\u0000`. Unicode escapes and valid surrogate pairs are accepted. Invalid UTF-8,
unpaired surrogates and embedded NUL in names fail. Arbitrary non-UTF-8 byte strings remain a
binary-only feature. Null object references use numeric zero; JSON `null` has no value type
in this schema and is rejected. Duplicate JSON keys and duplicate reflected field names fail.

Missing fields keep defaults. Unknown fields using the supported wire types are validated and
skipped by the staged loader; incompatible known types fail. A new, unsupported wire type
fails even on an unknown field. Extra envelope keys are accepted when their values use the
supported JSON value forms. Unknown versions fail. Object/field output order is stable, so an
unchanged graph and a load/save round trip produce identical text. The format is a text export
for inspection and diffing; asset cooking/streaming and migration remain later work.

## Bounds and verification

`FArchiveLimits` applies to the JSON input/output and intermediate binary representation.
Parsing accounts for nodes and decoded token/string storage as the tree grows and bounds
JSON envelope depth to `4 * MaxDepth + 8`. Structural arrays such as GUIDs do not consume the
reflected array-element limit. The binary bridge also
enforces the original reflected nesting, property, array, string, object and decoded allocation
limits. Parsing and binary staging have separate allocation budgets; they and the intermediate
buffers coexist, so `MaxAllocationBytes` is not a total resident-memory cap. As with binary,
allocator overhead and native constructor allocations are not a hard-bounded resource.
Use lower limits for untrusted files. `LoadFile` checks file size before reading; keep the file
stable while reading. JSON has more overhead than binary and may reach the byte limit sooner.

`JsonObjectArchiveTests.cpp` is registered by hand in the host test target. Its 11 regression
tests cover every reflected value type, inherited/nested fields, exact integer limits,
nonfinite floats, signed zero, UTF-8/escapes, cycles/outers/identity, GC, deterministic output,
defaults/schema changes, transient filtering, malformed input, numeric overflow, references,
conflicts, limits and atomic disk saves. Build and execution run only on GitHub Actions.
