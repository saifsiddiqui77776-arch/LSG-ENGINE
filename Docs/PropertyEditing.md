# Property information and modification hook (Phase 4.8)

Property descriptors already enumerate inherited fields through `LStruct::ForEachProperty`.
`FProperty` now provides the common Details panel hints directly:

| API | Behavior |
| --- | --- |
| `GetCategory()` | Category metadata, or `Default` for missing/empty metadata |
| `GetDisplayName()` | DisplayName metadata, or the property's name |
| `GetTooltip()` | Tooltip metadata, or an empty string |
| `IsEditable()` | EditAnywhere is set and VisibleAnywhere is not set |
| `GetClampMin(double&)`, `GetClampMax(double&)` | Parse a finite, locale-independent numeric bound; failure preserves the output |

The existing `GetMetaData`, `GetAllMetaData` and `HasMetaData` APIs remain available for
custom keys. Native registration can set hints with `LSG::Reflection::SetMeta` or
`FProperty::SetMetaData`; HeaderTool generates these calls from quoted annotation arguments.
See the [HeaderTool grammar and example](../Engine/Source/Programs/HeaderTool/README.md).
Metadata is part of the registered schema, not per-object serialized data. Finalize it during
registration before concurrent readers begin.

Hints do not automatically clamp data, block programmatic assignment or alter save/load.
Each bound is parsed independently; a consumer should reject an inverted min/max range before
creating a control. Edit/visibility flags describe editor behavior only. VisibleAnywhere wins
over EditAnywhere when both are set. Blueprint access flags remain separate.

## Before editing an object

`LObject::Modify()` offers a runtime integration point for the later editor transaction system.
Install an `IObjectModificationHandler` through `FScopedObjectModificationHandler`, then call
`Modify()` before changing a Transactional object's values. The handler's `RecordObject` must
capture the old state synchronously and return true only if capture succeeds.

```cpp
#include "Objects/ObjectModification.h"

// Recorder is an application implementation of IObjectModificationHandler.
FScopedObjectModificationHandler RecordingScope(&Recorder);
Registry.CancelGarbageCollection();  // before changing roots or object references
if (Object.Modify()) {
    // Apply the edit after Recorder has captured the old state.
}
```

The handler is borrowed and must outlive its scope. Scopes restore their previous handler in
LIFO order. A null handler suspends recording until that scope ends. The installed handler is
thread-local; all object access and recording still belong on the game thread. A handler may
not destroy its argument or change handler scopes while recording. Recursive Modify calls
during any RecordObject callback return false, including calls on another object.

Modify returns false for missing handlers, non-Transactional objects, PendingKill objects,
class defaults, recursive calls and a handler rejecting capture. It does not change data,
flags or identity. Transient objects may be recorded if they are Transactional: transient
disk persistence and editing history are independent policies. Repeated calls are forwarded;
deduplication belongs to the transaction handler. The callback runs without a registry lock.

This step adds the hook only. It does not implement snapshots, package dirty state,
undo/redo stacks, notifications or `FScopedTransaction`; those belong to Phase 11. Handlers
must arrange snapshot lifetimes and GC retention themselves. Modify does not root objects or
cancel GC; callers still cancel pending collection before editing reflected links or roots.

## Verification

Eight C++ regression tests cover generated metadata, fallback names/categories, edit flags,
finite clamp parsing, pre-edit capture and restoration by a handler, eligibility, nested/null
scopes, capture failure, recursion suppression and thread-local isolation. Three Python scanner
tests cover supported metadata, duplicate/unsafe annotations, Unicode and repeatable generation.
C++ builds and tests run only on GitHub Actions through Host tests and Android APK.
