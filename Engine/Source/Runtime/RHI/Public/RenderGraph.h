#pragma once

#include <functional>

#include "Containers/Array.h"
#include "Containers/LString.h"
#include "CoreTypes.h"
#include "RHICommandList.h"
#include "RHIDevice.h"
#include "RHIResources.h"
#include "RHITypes.h"
#include "Templates/SmartPointers.h"

/** Handle to a texture registered in FRenderGraph. */
struct FRGTextureHandle {
    uint32 Index = UINT32_MAX;
    bool IsValid() const { return Index != UINT32_MAX; }
    bool operator==(const FRGTextureHandle& Other) const { return Index == Other.Index; }
    bool operator!=(const FRGTextureHandle& Other) const { return Index != Other.Index; }
};

/** Handle to a buffer registered in FRenderGraph. */
struct FRGBufferHandle {
    uint32 Index = UINT32_MAX;
    bool IsValid() const { return Index != UINT32_MAX; }
    bool operator==(const FRGBufferHandle& Other) const { return Index == Other.Index; }
    bool operator!=(const FRGBufferHandle& Other) const { return Index != Other.Index; }
};

/** Aliasing and lifetime details; byte counts are texel payload estimates, excluding driver padding. */
struct FRGTransientAllocationInfo {
    LString Name;
    bool bIsTexture = true;
    uint32 FirstPassIndex = 0;
    uint32 LastPassIndex = 0;
    uint32 AliasPoolIndex = 0;
    uint64 OffsetBytes = 0;
    uint64 SizeBytes = 0;
};

/** Summary statistics from compiling a render graph. */
struct FRGCompileStats {
    uint32 TotalPasses = 0;
    uint32 ExecutedPasses = 0;
    uint32 CulledPasses = 0;
    uint32 SynthesizedBarriers = 0;
    uint32 TransientResourceCount = 0;
    uint32 AliasPoolCount = 0;
    uint64 UnaliasedTransientBytes = 0;
    uint64 AliasedTransientBytes = 0;
};

class FRenderGraph;

/** Context passed to pass execution callbacks to resolve handles to live RHI resources. */
class FRGPassContext {
public:
    explicit FRGPassContext(const FRenderGraph& InGraph) : Graph(InGraph) {}

    IRHITexture* GetTexture(FRGTextureHandle Handle) const;
    IRHIBuffer* GetBuffer(FRGBufferHandle Handle) const;

private:
    const FRenderGraph& Graph;
};

/** Builder used during pass setup to declare resource reads, writes and side effects. */
class FRGPassBuilder {
public:
    FRGPassBuilder(FRenderGraph& InGraph, uint32 InPassIndex)
        : Graph(InGraph), PassIndex(InPassIndex) {}

    FRGTextureHandle ReadTexture(FRGTextureHandle Handle, EResourceState State);
    FRGTextureHandle WriteTexture(FRGTextureHandle Handle, EResourceState State);
    FRGBufferHandle ReadBuffer(FRGBufferHandle Handle, EResourceState State);
    FRGBufferHandle WriteBuffer(FRGBufferHandle Handle, EResourceState State);
    void SetSideEffect(bool bInSideEffect = true);

private:
    FRenderGraph& Graph;
    uint32 PassIndex = 0;
};

/**
 * Frame-scoped Render Graph with topological scheduling, dead-pass culling,
 * transient resource lifetime aliasing and automatic RHI barrier synthesis.
 * Keep the graph alive until its command list completes. Reset/re-execute only
 * after its fence signals. Compatible logical resources share one physical allocation.
 */
class FRenderGraph {
public:
    using FSetupCallback = std::function<void(FRGPassBuilder&)>;
    using FExecuteCallback = std::function<void(FRGPassContext&, IRHICommandList&)>;

    FRenderGraph() = default;
    ~FRenderGraph() = default;
    FRenderGraph(const FRenderGraph&) = delete;
    FRenderGraph& operator=(const FRenderGraph&) = delete;

    void Reset();

    FRGTextureHandle CreateTexture(const LString& Name, const FTextureDesc& Desc);
    FRGBufferHandle CreateBuffer(const LString& Name, const FBufferDesc& Desc);

    FRGTextureHandle ImportTexture(const LString& Name, IRHITexture* ExternalTexture,
                                   EResourceState InitialState,
                                   EResourceState FinalState = EResourceState::Undefined);
    FRGBufferHandle ImportBuffer(const LString& Name, IRHIBuffer* ExternalBuffer,
                                 EResourceState InitialState,
                                 EResourceState FinalState = EResourceState::Undefined);

    void AddPass(const LString& Name, FSetupCallback Setup, FExecuteCallback Execute);

    bool Compile();
    bool Execute(IRHIDevice& Device, IRHICommandList& CommandList);

    bool IsCompiled() const { return bCompiled; }
    const FRGCompileStats& GetStats() const { return Stats; }
    const TArray<FRGTransientAllocationInfo>& GetTransientAllocations() const {
        return TransientAllocations;
    }
    const FRGTransientAllocationInfo* FindTransientAllocation(FRGTextureHandle Handle) const;
    const FRGTransientAllocationInfo* FindTransientAllocation(FRGBufferHandle Handle) const;
    const TArray<LString>& GetCompiledPassOrder() const { return CompiledPassNames; }

private:
    friend class FRGPassBuilder;
    friend class FRGPassContext;

    struct FTextureNode {
        LString Name;
        FTextureDesc Desc;
        bool bImported = false;
        IRHITexture* ImportedPtr = nullptr;
        EResourceState InitialState = EResourceState::Undefined;
        EResourceState FinalState = EResourceState::Undefined;
        TUniquePtr<IRHITexture> OwnedTransient;
        int32 PhysicalIndex = -1;
        int32 FirstPassOrder = -1;
        int32 LastPassOrder = -1;
        int32 TransientAllocIndex = -1;
        uint64 SizeBytes = 0;
    };

    struct FBufferNode {
        LString Name;
        FBufferDesc Desc;
        bool bImported = false;
        IRHIBuffer* ImportedPtr = nullptr;
        EResourceState InitialState = EResourceState::Undefined;
        EResourceState FinalState = EResourceState::Undefined;
        TUniquePtr<IRHIBuffer> OwnedTransient;
        int32 PhysicalIndex = -1;
        int32 FirstPassOrder = -1;
        int32 LastPassOrder = -1;
        int32 TransientAllocIndex = -1;
        uint64 SizeBytes = 0;
    };

    struct FResourceAccess {
        bool bIsTexture = true;
        bool bIsWrite = false;
        bool bIsRead = false;
        uint32 ResourceIndex = 0;
        EResourceState RequiredState = EResourceState::Undefined;
    };

    struct FBarrierOp {
        bool bIsTexture = true;
        uint32 ResourceIndex = 0;
        EResourceState Before = EResourceState::Undefined;
        EResourceState After = EResourceState::Undefined;
    };

    struct FPassNode {
        LString Name;
        FExecuteCallback Execute;
        TArray<FResourceAccess> Accesses;
        TArray<FBarrierOp> PreBarriers;
        bool bSideEffect = false;
        bool bCulled = false;
    };

    void RecordAccess(uint32 PassIndex, bool bIsTexture, bool bIsWrite, uint32 ResourceIndex,
                      EResourceState State);
    void ComputeAliasing();
    void ComputeBarriers();
    IRHITexture* ResolveTexture(uint32 Index) const;
    IRHIBuffer* ResolveBuffer(uint32 Index) const;

    TArray<FTextureNode> Textures;
    TArray<FBufferNode> Buffers;
    TArray<FPassNode> Passes;
    TArray<uint32> SortedPassIndices;
    TArray<LString> CompiledPassNames;
    TArray<FBarrierOp> FinalBarriers;
    TArray<FRGTransientAllocationInfo> TransientAllocations;
    FRGCompileStats Stats;
    bool bCompiled = false;
    bool bHasErrors = false;
};
