#include "RenderGraph.h"

#include <algorithm>

#include "Logging.h"

namespace {

bool IntervalsOverlap(int32 FirstA, int32 LastA, int32 FirstB, int32 LastB) {
    return FirstA <= LastB && FirstB <= LastA;
}

bool SameLayout(const FTextureDesc& A, const FTextureDesc& B) {
    return A.Width == B.Width && A.Height == B.Height && A.MipLevels == B.MipLevels &&
           A.Format == B.Format && A.Usage == B.Usage;
}

bool SameLayout(const FBufferDesc& A, const FBufferDesc& B) {
    return A.Size == B.Size && A.Usage == B.Usage && A.bHostVisible == B.bHostVisible;
}

}  // namespace

IRHITexture* FRGPassContext::GetTexture(FRGTextureHandle Handle) const {
    return Graph.ResolveTexture(Handle.Index);
}

IRHIBuffer* FRGPassContext::GetBuffer(FRGBufferHandle Handle) const {
    return Graph.ResolveBuffer(Handle.Index);
}

FRGTextureHandle FRGPassBuilder::ReadTexture(FRGTextureHandle Handle, EResourceState State) {
    Graph.RecordAccess(PassIndex, true, false, Handle.Index, State);
    return Handle;
}

FRGTextureHandle FRGPassBuilder::WriteTexture(FRGTextureHandle Handle, EResourceState State) {
    Graph.RecordAccess(PassIndex, true, true, Handle.Index, State);
    return Handle;
}

FRGBufferHandle FRGPassBuilder::ReadBuffer(FRGBufferHandle Handle, EResourceState State) {
    Graph.RecordAccess(PassIndex, false, false, Handle.Index, State);
    return Handle;
}

FRGBufferHandle FRGPassBuilder::WriteBuffer(FRGBufferHandle Handle, EResourceState State) {
    Graph.RecordAccess(PassIndex, false, true, Handle.Index, State);
    return Handle;
}

void FRGPassBuilder::SetSideEffect(bool bInSideEffect) {
    Graph.Passes[static_cast<int32>(PassIndex)].bSideEffect = bInSideEffect;
}

void FRenderGraph::Reset() {
    Textures.Empty();
    Buffers.Empty();
    Passes.Empty();
    SortedPassIndices.Empty();
    CompiledPassNames.Empty();
    FinalBarriers.Empty();
    TransientAllocations.Empty();
    Stats = {};
    bCompiled = false;
    bHasErrors = false;
}

FRGTextureHandle FRenderGraph::CreateTexture(const LString& Name, const FTextureDesc& Desc) {
    bCompiled = false;
    FTextureNode Node;
    Node.Name = Name;
    Node.Desc = Desc;
    if (Node.Desc.DebugName.IsEmpty()) Node.Desc.DebugName = Name;
    uint32 W = Desc.Width;
    uint32 H = Desc.Height;
    if (W == 0 || H == 0 || Desc.MipLevels == 0 || Desc.MipLevels > 32 ||
        ComputeImageDataSize(Desc.Format, W, H) == 0) {
        bHasErrors = true;
    } else {
        for (uint32 Mip = 0; Mip < Desc.MipLevels; ++Mip) {
            Node.SizeBytes += ComputeImageDataSize(Desc.Format, W, H);
            W = std::max(1u, W / 2);
            H = std::max(1u, H / 2);
        }
    }
    const uint32 Index = static_cast<uint32>(Textures.Num());
    Textures.Add(std::move(Node));
    return {Index};
}

FRGBufferHandle FRenderGraph::CreateBuffer(const LString& Name, const FBufferDesc& Desc) {
    bCompiled = false;
    FBufferNode Node;
    Node.Name = Name;
    Node.Desc = Desc;
    if (Node.Desc.DebugName.IsEmpty()) Node.Desc.DebugName = Name;
    Node.SizeBytes = Desc.Size;
    if (Desc.Size == 0) bHasErrors = true;
    const uint32 Index = static_cast<uint32>(Buffers.Num());
    Buffers.Add(std::move(Node));
    return {Index};
}

FRGTextureHandle FRenderGraph::ImportTexture(const LString& Name, IRHITexture* ExternalTexture,
                                             EResourceState InitialState,
                                             EResourceState FinalState) {
    bCompiled = false;
    for (int32 I = 0; I < Textures.Num(); ++I) {
        if (Textures[I].bImported && Textures[I].ImportedPtr == ExternalTexture) {
            if (Textures[I].InitialState != InitialState || Textures[I].FinalState != FinalState)
                bHasErrors = true;
            return {static_cast<uint32>(I)};
        }
    }
    FTextureNode Node;
    Node.Name = Name;
    Node.bImported = true;
    Node.ImportedPtr = ExternalTexture;
    if (ExternalTexture != nullptr) Node.Desc = ExternalTexture->GetDesc();
    else bHasErrors = true;
    Node.InitialState = InitialState;
    Node.FinalState = FinalState;
    const uint32 Index = static_cast<uint32>(Textures.Num());
    Textures.Add(std::move(Node));
    return {Index};
}

FRGBufferHandle FRenderGraph::ImportBuffer(const LString& Name, IRHIBuffer* ExternalBuffer,
                                           EResourceState InitialState, EResourceState FinalState) {
    bCompiled = false;
    for (int32 I = 0; I < Buffers.Num(); ++I) {
        if (Buffers[I].bImported && Buffers[I].ImportedPtr == ExternalBuffer) {
            if (Buffers[I].InitialState != InitialState || Buffers[I].FinalState != FinalState)
                bHasErrors = true;
            return {static_cast<uint32>(I)};
        }
    }
    FBufferNode Node;
    Node.Name = Name;
    Node.bImported = true;
    Node.ImportedPtr = ExternalBuffer;
    if (ExternalBuffer != nullptr) {
        Node.Desc = {ExternalBuffer->GetSize(), ExternalBuffer->GetUsage(),
                     ExternalBuffer->IsHostVisible(), Name};
    } else bHasErrors = true;
    Node.InitialState = InitialState;
    Node.FinalState = FinalState;
    const uint32 Index = static_cast<uint32>(Buffers.Num());
    Buffers.Add(std::move(Node));
    return {Index};
}

void FRenderGraph::AddPass(const LString& Name, FSetupCallback Setup, FExecuteCallback Execute) {
    bCompiled = false;
    FPassNode Pass;
    Pass.Name = Name;
    Pass.Execute = std::move(Execute);
    const uint32 Index = static_cast<uint32>(Passes.Num());
    Passes.Add(std::move(Pass));
    if (Setup) {
        FRGPassBuilder Builder(*this, Index);
        Setup(Builder);
    }
}

void FRenderGraph::RecordAccess(uint32 PassIndex, bool bIsTexture, bool bIsWrite,
                                uint32 ResourceIndex, EResourceState State) {
    if (PassIndex >= static_cast<uint32>(Passes.Num()) || State == EResourceState::Undefined ||
        ResourceIndex >= static_cast<uint32>(bIsTexture ? Textures.Num() : Buffers.Num())) {
        bHasErrors = true;
        return;
    }
    FPassNode& Pass = Passes[static_cast<int32>(PassIndex)];
    for (auto& Access : Pass.Accesses) {
        if (Access.bIsTexture == bIsTexture && Access.ResourceIndex == ResourceIndex) {
            if (Access.RequiredState != State) bHasErrors = true;
            Access.bIsWrite |= bIsWrite;
            Access.bIsRead |= !bIsWrite;
            return;
        }
    }
    FResourceAccess Access;
    Access.bIsTexture = bIsTexture;
    Access.bIsWrite = bIsWrite;
    Access.bIsRead = !bIsWrite;
    Access.ResourceIndex = ResourceIndex;
    Access.RequiredState = State;
    Pass.Accesses.Add(Access);
}

bool FRenderGraph::Compile() {
    bCompiled = false;
    SortedPassIndices.Empty();
    CompiledPassNames.Empty();
    FinalBarriers.Empty();
    TransientAllocations.Empty();
    Stats = {};
    Stats.TotalPasses = static_cast<uint32>(Passes.Num());
    if (bHasErrors) {
        LOG(LogRHI, Error, "RenderGraph has invalid resources, handles or conflicting pass states");
        return false;
    }
    for (auto& Pass : Passes) {
        Pass.PreBarriers.Empty();
        Pass.bCulled = false;
    }
    for (auto& Tex : Textures) {
        Tex.FirstPassOrder = Tex.LastPassOrder = Tex.TransientAllocIndex = Tex.PhysicalIndex = -1;
        Tex.OwnedTransient.reset();
    }
    for (auto& Buf : Buffers) {
        Buf.FirstPassOrder = Buf.LastPassOrder = Buf.TransientAllocIndex = Buf.PhysicalIndex = -1;
        Buf.OwnedTransient.reset();
    }

    const int32 Count = Passes.Num();
    TArray<TArray<int32>> Edges;
    TArray<TArray<int32>> Producers;
    TArray<bool> Live;
    Edges.SetNum(Count);
    Producers.SetNum(Count);
    Live.SetNum(Count);
    auto AddEdge = [&](int32 From, int32 To, bool bDataDependency) {
        if (From < 0 || From == To) return;
        if (!Edges[From].Contains(To)) Edges[From].Add(To);
        if (bDataDependency && !Producers[To].Contains(From)) Producers[To].Add(From);
    };

    // Writers define successive versions. A transient read before the first writer
    // consumes that first version, allowing producer declarations after consumers.
    auto BuildDependencies = [&](bool bTexture, int32 Resource, bool bImported,
                                 EResourceState InitialState) {
        TArray<int32> Writers;
        TArray<int32> Readers;
        for (int32 P = 0; P < Count; ++P) {
            for (const auto& Access : Passes[P].Accesses) {
                if (Access.bIsTexture == bTexture &&
                    Access.ResourceIndex == static_cast<uint32>(Resource)) {
                    if (Access.bIsWrite) Writers.Add(P);
                    if (Access.bIsRead) Readers.Add(P);
                }
            }
        }
        for (int32 W = 1; W < Writers.Num(); ++W) AddEdge(Writers[W - 1], Writers[W], false);
        if (bImported && !Writers.IsEmpty()) Live[Writers.Last()] = true;
        for (const int32 Reader : Readers) {
            int32 Version = -1;
            for (int32 W = 0; W < Writers.Num() && Writers[W] < Reader; ++W) Version = W;
            if (Version < 0 && (!bImported || InitialState == EResourceState::Undefined)) {
                if (Writers.IsEmpty() || Writers[0] == Reader) {
                    LOG(LogRHI, Error, "RenderGraph reads an uninitialized resource");
                    return false;
                }
                Version = 0;
            }
            if (Version >= 0) AddEdge(Writers[Version], Reader, true);
            if (Version + 1 < Writers.Num()) AddEdge(Reader, Writers[Version + 1], false);
        }
        return true;
    };
    for (int32 I = 0; I < Textures.Num(); ++I)
        if (!BuildDependencies(true, I, Textures[I].bImported, Textures[I].InitialState)) return false;
    for (int32 I = 0; I < Buffers.Num(); ++I)
        if (!BuildDependencies(false, I, Buffers[I].bImported, Buffers[I].InitialState)) return false;

    TArray<int32> Work;
    for (int32 P = 0; P < Count; ++P) {
        Live[P] = Live[P] || Passes[P].bSideEffect;
        if (Live[P]) Work.Add(P);
    }
    for (int32 Cursor = 0; Cursor < Work.Num(); ++Cursor) {
        for (const int32 Producer : Producers[Work[Cursor]]) {
            if (!Live[Producer]) {
                Live[Producer] = true;
                Work.Add(Producer);
            }
        }
    }

    TArray<int32> InDegree;
    InDegree.SetNum(Count);
    for (int32 P = 0; P < Count; ++P) {
        Passes[P].bCulled = !Live[P];
        if (!Live[P]) { ++Stats.CulledPasses; continue; }
        for (const int32 To : Edges[P]) if (Live[To]) ++InDegree[To];
    }
    // Stable Kahn sort over live passes only.
    while (SortedPassIndices.Num() < Work.Num()) {
        int32 Next = -1;
        for (int32 P = 0; P < Count; ++P) {
            if (Live[P] && InDegree[P] == 0) { Next = P; break; }
        }
        if (Next < 0) {
            LOG(LogRHI, Error, "RenderGraph compilation failed: cycle detected");
            return false;
        }
        InDegree[Next] = -1;
        SortedPassIndices.Add(static_cast<uint32>(Next));
        CompiledPassNames.Add(Passes[Next].Name);
        for (const int32 To : Edges[Next]) if (Live[To]) --InDegree[To];
    }
    Stats.ExecutedPasses = static_cast<uint32>(SortedPassIndices.Num());
    for (int32 Order = 0; Order < SortedPassIndices.Num(); ++Order) {
        for (const auto& Access : Passes[static_cast<int32>(SortedPassIndices[Order])].Accesses) {
            auto SetLifetime = [Order](auto& Node) {
                if (Node.FirstPassOrder < 0) Node.FirstPassOrder = Order;
                Node.LastPassOrder = Order;
            };
            if (Access.bIsTexture) SetLifetime(Textures[static_cast<int32>(Access.ResourceIndex)]);
            else SetLifetime(Buffers[static_cast<int32>(Access.ResourceIndex)]);
        }
    }
    ComputeAliasing();
    ComputeBarriers();
    bCompiled = true;
    return true;
}

void FRenderGraph::ComputeAliasing() {
    // Each slot owns one physical resource. Check every occupant of a candidate
    // slot; checking only its original owner can alias two overlapping successors.
    auto Place = [&](auto& Nodes, bool bTexture, uint32 Pool) {
        uint64 Peak = 0;
        for (int32 I = 0; I < Nodes.Num(); ++I) {
            auto& Node = Nodes[I];
            Node.PhysicalIndex = I;
            if (Node.bImported || Node.FirstPassOrder < 0) continue;
            int32 Owner = -1;
            for (int32 Candidate = 0; Candidate < I; ++Candidate) {
                if (Nodes[Candidate].bImported || Nodes[Candidate].FirstPassOrder < 0 ||
                    Nodes[Candidate].PhysicalIndex != Candidate ||
                    !SameLayout(Node.Desc, Nodes[Candidate].Desc)) continue;
                bool bConflict = false;
                for (int32 Prev = Candidate; Prev < I; ++Prev) {
                    if (Nodes[Prev].PhysicalIndex == Candidate &&
                        IntervalsOverlap(Node.FirstPassOrder, Node.LastPassOrder,
                                         Nodes[Prev].FirstPassOrder, Nodes[Prev].LastPassOrder)) {
                        bConflict = true;
                        break;
                    }
                }
                if (!bConflict) { Owner = Candidate; break; }
            }
            FRGTransientAllocationInfo Info;
            Info.Name = Node.Name;
            Info.bIsTexture = bTexture;
            Info.FirstPassIndex = static_cast<uint32>(Node.FirstPassOrder);
            Info.LastPassIndex = static_cast<uint32>(Node.LastPassOrder);
            Info.AliasPoolIndex = Pool;
            Info.SizeBytes = Node.SizeBytes;
            if (Owner >= 0) {
                Node.PhysicalIndex = Owner;
                Info.OffsetBytes = TransientAllocations[Nodes[Owner].TransientAllocIndex].OffsetBytes;
            } else {
                Info.OffsetBytes = Peak;
                Peak += Node.SizeBytes;
            }
            Node.TransientAllocIndex = TransientAllocations.Num();
            TransientAllocations.Add(std::move(Info));
            ++Stats.TransientResourceCount;
            Stats.UnaliasedTransientBytes += Node.SizeBytes;
        }
        Stats.AliasedTransientBytes += Peak;
        if (Peak > 0) ++Stats.AliasPoolCount;
    };
    Place(Textures, true, 0);
    Place(Buffers, false, 1);
}

void FRenderGraph::ComputeBarriers() {
    auto Track = [&](auto& Nodes, bool bTexture) {
        TArray<EResourceState> States;
        TArray<bool> Writes;
        States.SetNum(Nodes.Num());
        Writes.SetNum(Nodes.Num());
        for (int32 I = 0; I < Nodes.Num(); ++I)
            States[I] = Nodes[I].bImported ? Nodes[I].InitialState : EResourceState::Undefined;
        for (const uint32 P : SortedPassIndices) {
            auto& Pass = Passes[static_cast<int32>(P)];
            for (const auto& Access : Pass.Accesses) {
                if (Access.bIsTexture != bTexture) continue;
                const int32 Physical = Nodes[static_cast<int32>(Access.ResourceIndex)].PhysicalIndex;
                const EResourceState Before = States[Physical];
                if (Before != Access.RequiredState ||
                    (Before != EResourceState::Undefined && (Writes[Physical] || Access.bIsWrite))) {
                    Pass.PreBarriers.Add({bTexture, Access.ResourceIndex, Before, Access.RequiredState});
                    ++Stats.SynthesizedBarriers;
                }
                States[Physical] = Access.RequiredState;
                Writes[Physical] = Access.bIsWrite;
            }
        }
        for (int32 I = 0; I < Nodes.Num(); ++I) {
            if (Nodes[I].bImported && Nodes[I].FirstPassOrder >= 0 &&
                Nodes[I].FinalState != EResourceState::Undefined && States[I] != Nodes[I].FinalState) {
                FinalBarriers.Add({bTexture, static_cast<uint32>(I), States[I], Nodes[I].FinalState});
                ++Stats.SynthesizedBarriers;
            }
        }
    };
    Track(Textures, true);
    Track(Buffers, false);
}

bool FRenderGraph::Execute(IRHIDevice& Device, IRHICommandList& CommandList) {
    if (!bCompiled && !Compile()) return false;
    for (int32 I = 0; I < Textures.Num(); ++I) {
        auto& Node = Textures[I];
        if (!Node.bImported && Node.FirstPassOrder >= 0 && Node.PhysicalIndex == I &&
            !Node.OwnedTransient) {
            Node.OwnedTransient = Device.CreateTexture(Node.Desc);
            if (!Node.OwnedTransient) return false;
        }
    }
    for (int32 I = 0; I < Buffers.Num(); ++I) {
        auto& Node = Buffers[I];
        if (!Node.bImported && Node.FirstPassOrder >= 0 && Node.PhysicalIndex == I &&
            !Node.OwnedTransient) {
            Node.OwnedTransient = Device.CreateBuffer(Node.Desc);
            if (!Node.OwnedTransient) return false;
        }
    }
    auto Emit = [&](const TArray<FBarrierOp>& Ops) {
        TArray<FRHIBarrier> Barriers;
        for (const auto& Op : Ops) {
            FRHIBarrier B;
            if (Op.bIsTexture) B.Texture = ResolveTexture(Op.ResourceIndex);
            else B.Buffer = ResolveBuffer(Op.ResourceIndex);
            B.Before = Op.Before;
            B.After = Op.After;
            Barriers.Add(B);
        }
        if (!Barriers.IsEmpty())
            CommandList.ResourceBarrier(Barriers.GetData(), static_cast<uint32>(Barriers.Num()));
    };
    FRGPassContext Context(*this);
    for (const uint32 P : SortedPassIndices) {
        const auto& Pass = Passes[static_cast<int32>(P)];
        CommandList.BeginDebugMarker(*Pass.Name);
        Emit(Pass.PreBarriers);
        if (Pass.Execute) Pass.Execute(Context, CommandList);
        CommandList.EndDebugMarker();
    }
    Emit(FinalBarriers);
    return true;
}

const FRGTransientAllocationInfo* FRenderGraph::FindTransientAllocation(FRGTextureHandle Handle) const {
    if (Handle.Index >= static_cast<uint32>(Textures.Num())) return nullptr;
    const int32 Index = Textures[static_cast<int32>(Handle.Index)].TransientAllocIndex;
    return Index >= 0 ? &TransientAllocations[Index] : nullptr;
}

const FRGTransientAllocationInfo* FRenderGraph::FindTransientAllocation(FRGBufferHandle Handle) const {
    if (Handle.Index >= static_cast<uint32>(Buffers.Num())) return nullptr;
    const int32 Index = Buffers[static_cast<int32>(Handle.Index)].TransientAllocIndex;
    return Index >= 0 ? &TransientAllocations[Index] : nullptr;
}

IRHITexture* FRenderGraph::ResolveTexture(uint32 Index) const {
    if (Index >= static_cast<uint32>(Textures.Num())) return nullptr;
    const auto& Node = Textures[static_cast<int32>(Index)];
    if (Node.bImported) return Node.ImportedPtr;
    return Node.PhysicalIndex >= 0 ? Textures[Node.PhysicalIndex].OwnedTransient.get() : nullptr;
}

IRHIBuffer* FRenderGraph::ResolveBuffer(uint32 Index) const {
    if (Index >= static_cast<uint32>(Buffers.Num())) return nullptr;
    const auto& Node = Buffers[static_cast<int32>(Index)];
    if (Node.bImported) return Node.ImportedPtr;
    return Node.PhysicalIndex >= 0 ? Buffers[Node.PhysicalIndex].OwnedTransient.get() : nullptr;
}
