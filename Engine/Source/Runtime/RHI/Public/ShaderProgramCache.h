#pragma once

#include <map>
#include <string>
#include <vector>
#include "Containers/LString.h"
#include "CoreTypes.h"

struct FShaderProgramBinary {
    uint32 Format = 0;
    std::vector<uint8> Data;
};
/** Bounded portable envelope, exact identity comparison, checksum and atomic disk replacement. */
class FShaderProgramCache {
public:
    bool Load(const LString& Path);
    bool Save(const LString& Path) const;
    const FShaderProgramBinary* Find(const std::string& Key) const;
    void Put(std::string Key, FShaderProgramBinary Binary);
    uint64 Size() const;
private:
    std::map<std::string, FShaderProgramBinary> Entries;
};
