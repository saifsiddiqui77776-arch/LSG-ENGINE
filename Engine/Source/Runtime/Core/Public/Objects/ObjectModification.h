#pragma once

class LObject;

/** Editor integration point. Capture the object's pre-edit state synchronously.
 * Game thread only. Implementations must not destroy the object or change handler scopes
 * inside RecordObject. Return false when capture fails; the caller should then skip its edit.
 */
class IObjectModificationHandler {
public:
    virtual ~IObjectModificationHandler() = default;
    virtual bool RecordObject(LObject& Object) = 0;
};

/** Installs a borrowed handler for this thread; restores the previous handler on destruction.
 * Stack lifetime and LIFO destruction are required. A null handler temporarily suspends recording.
 * The handler must outlive this scope. Does not provide transactions, snapshots or undo history.
 */
class FScopedObjectModificationHandler {
public:
    explicit FScopedObjectModificationHandler(IObjectModificationHandler* Handler);
    ~FScopedObjectModificationHandler();
    FScopedObjectModificationHandler(const FScopedObjectModificationHandler&) = delete;
    FScopedObjectModificationHandler& operator=(const FScopedObjectModificationHandler&) = delete;
private:
    IObjectModificationHandler* Previous;
};
