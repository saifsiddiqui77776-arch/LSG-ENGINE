#pragma once

#include "Objects/ObjectModification.h"
#include "Objects/Object.h"
#include <memory>
#include <string>
#include <vector>

namespace LSG::Editor {
/** Game-thread reflected property history. Registry and immutable schemas must outlive it.
 * Captures all registered values, including transient fields; identity/create/delete are separate.
 * Nested scopes coalesce. Cancel rolls back the entire outer transaction. */
class FTransactionManager final : public IObjectModificationHandler {
public:
    explicit FTransactionManager(FObjectRegistry& Registry, std::size_t MaxEntries = 128,
                                 std::size_t MaxBytes = 8 * 1024 * 1024);
    ~FTransactionManager() override;
    bool RecordObject(LObject& Object) override { return CaptureObject(Object); }
    bool Undo();
    bool Redo();
    bool CanUndo() const;
    bool CanRedo() const;
    bool IsDirty() const;
    void MarkSaved();
    void Clear();
    std::vector<std::string> GetHistory() const;
    std::size_t GetCursor() const;
    unsigned GetRevision() const;
private:
    friend class FScopedTransaction;
    struct FImpl;
    std::unique_ptr<FImpl> Impl;
    void Begin(std::string Label);
    void End(bool bCancel);
    bool CaptureObject(LObject& Object);
};

/** Call Object.Modify() before each edit; duplicate captures are deduplicated. */
class FScopedTransaction {
public:
    FScopedTransaction(FTransactionManager& Manager, std::string Label);
    ~FScopedTransaction();
    FScopedTransaction(const FScopedTransaction&) = delete;
    FScopedTransaction& operator=(const FScopedTransaction&) = delete;
    void Cancel() { bCanceled = true; }
private:
    FTransactionManager& Manager;
    FScopedObjectModificationHandler Handler;
    bool bCanceled = false;
};
} // namespace LSG::Editor
