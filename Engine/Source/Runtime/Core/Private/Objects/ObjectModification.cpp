#include "Objects/ObjectModification.h"

#include "Objects/Object.h"

namespace {
thread_local IObjectModificationHandler* ActiveHandler = nullptr;
thread_local bool bRecording = false;
}

FScopedObjectModificationHandler::FScopedObjectModificationHandler(IObjectModificationHandler* Handler)
    : Previous(ActiveHandler) { ActiveHandler = Handler; }

FScopedObjectModificationHandler::~FScopedObjectModificationHandler() { ActiveHandler = Previous; }

bool LObject::Modify() {
    if (!HasAnyFlags(EObjectFlags::Transactional) ||
        HasAnyFlags(EObjectFlags::PendingKill | EObjectFlags::ClassDefaultObject) || !ActiveHandler || bRecording) {
        return false;
    }
    struct FRecordingGuard {
        FRecordingGuard() { bRecording = true; }
        ~FRecordingGuard() { bRecording = false; }
    } Guard;
    return ActiveHandler->RecordObject(*this);
}
