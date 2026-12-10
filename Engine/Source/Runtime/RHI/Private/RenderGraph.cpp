#include "RenderGraph.h"

#include <algorithm>

#include "Assert.h"
#include "Logging.h"

namespace {

uint64 AlignUp(uint64 Value, uint64 Alignment) {
    if (Alignment <= 1) {
        return Value;
    }
    return ((Value + Alignment - 1) / Alignment) * Alignment;
}

struct FMemoryInterval {
    uint32 FirstPass = 0;
    uint32 LastPass = 0;
    uint64 Offset = 0;
    uint64 Size = 0;
};

bool IntervalsOverlap(uint32 FirstA, uint32 LastA, uint32 FirstB, uint32 LastB) {
    return !(LastA < FirstB || LastB < FirstA);
}

uint64 FindFirstFitOffset(const TArray<FMemoryInterval>& Placed, uint32 FirstPass, uint32 LastPass,
                          uint64 Size, uint64 Alignment) {
    uint64 Candidate = 0;
    for (;;) {
        bool bConflict = false;
        uint64 NextCandidate = Candidate;
        for (int32 I = 0; I < Placed.Num(); ++I) {
            const FMemoryInterval& Item = Placed[I];
            if (!IntervalsOverlap(FirstPass, LastPass, Item.FirstPass, Item.LastPass)) {
                continue;
            }
            const uint64 CandidateEnd = Candidate + Size;
            const uint64 ItemEnd = Item.Offset + Item.Size;
            if (Candidate < ItemEnd && Item.Offset < CandidateEnd) {
                bConflict = true;
                const uint64 AlignedEnd = AlignUp(ItemEnd, Alignment);
                if (AlignedEnd > NextCandidate) {
                    NextCandidate = AlignedEnd;
                }
            }
        }
        if (!bConflict) {
            return Candidate;
        }
        Candidate = NextCandidate;
    }
}

bool SameTransientTextureLayout(const FTextureDesc& A, const FTextureDesc& B) {
    return A.Width == B.Width && A.Height == B.Height && A.MipLevels == B.MipLevels &&
           A.Format == B.Format && A.Usage == B.Usage;
}

bool SameTransientBufferLayout(const FBufferDesc& A, const FBufferDesc& B) {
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
    if (PassIndex < static_cast<uint32>(Graph.Passes.Num())) {
        Graph.Passes[static_cast<int32>(PassIndex)].bSideEffect = bInSideEffect;
    }
}

void FRenderGraph::Reset() {
    Textures.Empty();
    Buffers.Empty();
    Passes.Empty();
    SortedPassIndices.Empty();
    CompiledPassNames.Empty();
    FinalBarriers.Empty();
    TransientAllocations.Empty();
    Stats = FRGCompileStats{};
    bCompiled = false;
}

FRGTextureHandle FRenderGraph::CreateTexture(const LString& Name, const FTextureDesc& Desc) {
    bCompiled = false;
    FTextureNode Node;
    Node.Name = Name;
    Node.Desc = Desc;
    if (Node.Desc.DebugName.IsEmpty()) {
        Node.Desc.DebugName = Name;
    }
    Node.bImported = false;
    Node.SizeBytes = ComputeImageDataSize(Desc.Format, Desc.Width, Desc.Height);
    if (Node.SizeBytes == 0) {
        Node.SizeBytes = 256;
    }
    const uint32 Index = static_cast<uint32>(Textures.Num());
    Textures.Add(std::move(Node));
    return FRGTextureHandle{Index};
}

FRGBufferHandle FRenderGraph::CreateBuffer(const LString& Name, const FBufferDesc& Desc) {
    bCompiled = false;
    FBufferNode Node;
    Node.Name = Name;
    Node.Desc = Desc;
    if (Node.Desc.DebugName.IsEmpty()) {
        Node.Desc.DebugName = Name;
    }
    Node.bImported = false;
    Node.SizeBytes = Desc.Size > 0 ? Desc.Size : 64;
    const uint32 Index = static_cast<uint32>(Buffers.Num());
    Buffers.Add(std::move(Node));
    return FRGBufferHandle{Index};
}

FRGTextureHandle FRenderGraph::ImportTexture(const LString& Name, IRHITexture* ExternalTexture,
                                             EResourceState InitialState,
                                             EResourceState FinalState) {
    bCompiled = false;
    FTextureNode Node;
    Node.Name = Name;
    Node.bImported = true;
    Node.ImportedPtr = ExternalTexture;
    if (ExternalTexture != nullptr) {
        Node.Desc = ExternalTexture->GetDesc();
    }
    Node.InitialState = InitialState;
    Node.FinalState = FinalState;
    const uint32 Index = static_cast<uint32>(Textures.Num());
    Textures.Add(std::move(Node));
    return FRGTextureHandle{Index};
}

FRGBufferHandle FRenderGraph::ImportBuffer(const LString& Name, IRHIBuffer* ExternalBuffer,
                                           EResourceState InitialState, EResourceState FinalState) {
    bCompiled = false;
    FBufferNode Node;
    Node.Name = Name;
    Node.bImported = true;
    Node.ImportedPtr = ExternalBuffer;
    if (ExternalBuffer != nullptr) {
        Node.Desc.Size = ExternalBuffer->GetSize();
        Node.Desc.Usage = ExternalBuffer->GetUsage();
        Node.Desc.bHostVisible = ExternalBuffer->IsHostVisible();
    }
    Node.InitialState = InitialState;
    Node.FinalState = FinalState;
    const uint32 Index = static_cast<uint32>(Buffers.Num());
    Buffers.Add(std::move(Node));
    return FRGBufferHandle{Index};
}

void FRenderGraph::AddPass(const LString& Name, FSetupCallback Setup, FExecuteCallback Execute) {
    bCompiled = false;
    FPassNode Pass;
    Pass.Name = Name;
    Pass.Execute = std::move(Execute);
    const uint32 PassIndex = static_cast<uint32>(Passes.Num());
    Passes.Add(std::move(Pass));
    if (Setup) {
        FRGPassBuilder Builder(*this, PassIndex);
        Setup(Builder);
    }
}

void FRenderGraph::RecordAccess(uint32 PassIndex, bool bIsTexture, bool bIsWrite,
                                uint32 ResourceIndex, EResourceState State) {
    if (PassIndex >= static_cast<uint32>(Passes.Num())) {
        return;
    }
    if (bIsTexture && ResourceIndex >= static_cast<uint32>(Textures.Num())) {
        return;
    }
    if (!bIsTexture && ResourceIndex >= static_cast<uint32>(Buffers.Num())) {
        return;
    }
    FPassNode& Pass = Passes[static_cast<int32>(PassIndex)];
    for (int32 I = 0; I < Pass.Accesses.Num(); ++I) {
        FResourceAccess& Existing = Pass.Accesses[I];
        if (Existing.bIsTexture == bIsTexture && Existing.ResourceIndex == ResourceIndex) {
            Existing.bIsWrite = Existing.bIsWrite || bIsWrite;
            Existing.RequiredState = State;
            return;
        }
    }
    FResourceAccess Access;
    Access.bIsTexture = bIsTexture;
    Access.bIsWrite = bIsWrite;
    Access.ResourceIndex = ResourceIndex;
    Access.RequiredState = State;
    Pass.Accesses.Add(Access);
}

bool FRenderGraph::Compile() {
    SortedPassIndices.Empty();
    CompiledPassNames.Empty();
    FinalBarriers.Empty();
    TransientAllocations.Empty();
    Stats = FRGCompileStats{};
    bCompiled = false;

    const int32 NumPasses = Passes.Num();
    Stats.TotalPasses = static_cast<uint32>(NumPasses);

    for (int32 I = 0; I < NumPasses; ++I) {
        Passes[I].PreBarriers.Empty();
        Passes[I].bCulled = false;
    }
    for (int32 I = 0; I < Textures.Num(); ++I) {
        Textures[I].FirstPassOrder = -1;
        Textures[I].LastPassOrder = -1;
        Textures[I].TransientAllocIndex = -1;
        Textures[I].AliasTarget = nullptr;
    }
    for (int32 I = 0; I < Buffers.Num(); ++I) {
        Buffers[I].FirstPassOrder = -1;
        Buffers[I].LastPassOrder = -1;
        Buffers[I].TransientAllocIndex = -1;
        Buffers[I].AliasTarget = nullptr;
    }

    if (NumPasses == 0) {
        bCompiled = true;
        return true;
    }

    // Build pass DAG from resource read/write hazards in declaration order.
    TArray<TArray<int32>> Edges;
    Edges.SetNum(NumPasses);
    TArray<int32> InDegree;
    InDegree.SetNum(NumPasses);

    auto AddEdge = [&](int32 From, int32 To) {
        if (From < 0 || From == To) {
            return;
        }
        TArray<int32>& Out = Edges[From];
        for (int32 K = 0; K < Out.Num(); ++K) {
            if (Out[K] == To) {
                return;
            }
        }
        Out.Add(To);
        ++InDegree[To];
    };

    TArray<int32> TexLastWriter;
    TexLastWriter.SetNum(Textures.Num());
    for (int32 I = 0; I < TexLastWriter.Num(); ++I) TexLastWriter[I] = -1;

    TArray<TArray<int32>> TexReadersSinceWrite;
    TexReadersSinceWrite.SetNum(Textures.Num());

    TArray<int32> BufLastWriter;
    BufLastWriter.SetNum(Buffers.Num());
    for (int32 I = 0; I < BufLastWriter.Num(); ++I) BufLastWriter[I] = -1;

    TArray<TArray<int32>> BufReadersSinceWrite;
    BufReadersSinceWrite.SetNum(Buffers.Num());

    for (int32 P = 0; P < NumPasses; ++P) {
        const FPassNode& Pass = Passes[P];
        for (int32 A = 0; A < Pass.Accesses.Num(); ++A) {
            const FResourceAccess& Access = Pass.Accesses[A];
            if (Access.bIsTexture) {
                const int32 ResIdx = static_cast<int32>(Access.ResourceIndex);
                if (Access.bIsWrite) {
                    AddEdge(TexLastWriter[ResIdx], P);
                    for (int32 R = 0; R < TexReadersSinceWrite[ResIdx].Num(); ++R) {
                        AddEdge(TexReadersSinceWrite[ResIdx][R], P);
                    }
                    TexLastWriter[ResIdx] = P;
                    TexReadersSinceWrite[ResIdx].Empty();
                } else {
                    AddEdge(TexLastWriter[ResIdx], P);
                    TexReadersSinceWrite[ResIdx].Add(P);
                }
            } else {
                const int32 ResIdx = static_cast<int32>(Access.ResourceIndex);
                if (Access.bIsWrite) {
                    AddEdge(BufLastWriter[ResIdx], P);
                    for (int32 R = 0; R < BufReadersSinceWrite[ResIdx].Num(); ++R) {
                        AddEdge(BufReadersSinceWrite[ResIdx][R], P);
                    }
                    BufLastWriter[ResIdx] = P;
                    BufReadersSinceWrite[ResIdx].Empty();
                } else {
                    AddEdge(BufLastWriter[ResIdx], P);
                    BufReadersSinceWrite[ResIdx].Add(P);
                }
            }
        }
    }

    // Dead-pass culling: keep passes with side effects or writing imported resources, and their producers.
    TArray<bool> LivePass;
    LivePass.SetNum(NumPasses);
    TArray<int32> Worklist;
    for (int32 P = 0; P < NumPasses; ++P) {
        bool bKeep = Passes[P].bSideEffect;
        if (!bKeep) {
            for (int32 A = 0; A < Passes[P].Accesses.Num(); ++A) {
                const FResourceAccess& Access = Passes[P].Accesses[A];
                if (!Access.bIsWrite) {
                    continue;
                }
                if (Access.bIsTexture && Textures[static_cast<int32>(Access.ResourceIndex)].bImported) {
                    bKeep = true;
                    break;
                }
                if (!Access.bIsTexture && Buffers[static_cast<int32>(Access.ResourceIndex)].bImported) {
                    bKeep = true;
                    break;
                }
            }
        }
        if (bKeep) {
            LivePass[P] = true;
            Worklist.Add(P);
        }
    }

    // Build reverse dependency edges for backward liveness propagation.
    TArray<TArray<int32>> ReverseEdges;
    ReverseEdges.SetNum(NumPasses);
    for (int32 U = 0; U < NumPasses; ++U) {
        for (int32 K = 0; K < Edges[U].Num(); ++K) {
            ReverseEdges[Edges[U][K]].Add(U);
        }
    }
    for (int32 Cursor = 0; Cursor < Worklist.Num(); ++Cursor) {
        const int32 PassIdx = Worklist[Cursor];
        for (int32 K = 0; K < ReverseEdges[PassIdx].Num(); ++K) {
            const int32 Producer = ReverseEdges[PassIdx][K];
            if (!LivePass[Producer]) {
                LivePass[Producer] = true;
                Worklist.Add(Producer);
            }
        }
    }

    // Topological sort (Kahn's algorithm preserving declaration order tie-breaking).
    TArray<int32> Ready;
    for (int32 P = 0; P < NumPasses; ++P) {
        if (InDegree[P] == 0) {
            Ready.Add(P);
        }
    }

    TArray<uint32> TopoOrder;
    for (int32 Cursor = 0; Cursor < Ready.Num(); ++Cursor) {
        // Pick smallest index among ready items to keep order deterministic.
        int32 BestSlot = Cursor;
        for (int32 J = Cursor + 1; J < Ready.Num(); ++J) {
            if (Ready[J] < Ready[BestSlot]) {
                BestSlot = J;
            }
        }
        if (BestSlot != Cursor) {
            const int32 Tmp = Ready[Cursor];
            Ready[Cursor] = Ready[BestSlot];
            Ready[BestSlot] = Tmp;
        }
        const int32 U = Ready[Cursor];
        TopoOrder.Add(static_cast<uint32>(U));
        for (int32 K = 0; K < Edges[U].Num(); ++K) {
            const int32 V = Edges[U][K];
            if (--InDegree[V] == 0) {
                Ready.Add(V);
            }
        }
    }

    if (TopoOrder.Num() != NumPasses) {
        LOG(LogRHI, Error, "RenderGraph compilation failed: cycle detected");
        return false;
    }

    for (int32 I = 0; I < TopoOrder.Num(); ++I) {
        const uint32 PassIdx = TopoOrder[I];
        if (LivePass[static_cast<int32>(PassIdx)]) {
            SortedPassIndices.Add(PassIdx);
            CompiledPassNames.Add(Passes[static_cast<int32>(PassIdx)].Name);
        } else {
            Passes[static_cast<int32>(PassIdx)].bCulled = true;
            ++Stats.CulledPasses;
        }
    }
    Stats.ExecutedPasses = static_cast<uint32>(SortedPassIndices.Num());

    // Track resource states across sorted live passes to synthesize barriers and lifetimes.
    TArray<EResourceState> TexStates;
    TexStates.SetNum(Textures.Num());
    for (int32 I = 0; I < Textures.Num(); ++I) {
        TexStates[I] = Textures[I].bImported ? Textures[I].InitialState : EResourceState::Undefined;
    }

    TArray<EResourceState> BufStates;
    BufStates.SetNum(Buffers.Num());
    for (int32 I = 0; I < Buffers.Num(); ++I) {
        BufStates[I] = Buffers[I].bImported ? Buffers[I].InitialState : EResourceState::Undefined;
    }

    for (int32 Order = 0; Order < SortedPassIndices.Num(); ++Order) {
        FPassNode& Pass = Passes[static_cast<int32>(SortedPassIndices[Order])];
        for (int32 A = 0; A < Pass.Accesses.Num(); ++A) {
            const FResourceAccess& Access = Pass.Accesses[A];
            if (Access.bIsTexture) {
                const int32 Idx = static_cast<int32>(Access.ResourceIndex);
                FTextureNode& Tex = Textures[Idx];
                if (Tex.FirstPassOrder < 0) {
                    Tex.FirstPassOrder = Order;
                }
                Tex.LastPassOrder = Order;

                if (TexStates[Idx] != Access.RequiredState) {
                    FRHIBarrier Barrier;
                    Barrier.Texture = Tex.bImported ? Tex.ImportedPtr : nullptr;
                    Barrier.Before = TexStates[Idx];
                    Barrier.After = Access.RequiredState;
                    // Store resource index in Buffer pointer temporarily? No — resolve dynamically or
                    // store target in PreBarriers when pointer is known; for transient textures we
                    // patch the pointer right after allocation in Execute().
                    Pass.PreBarriers.Add(Barrier);
                    TexStates[Idx] = Access.RequiredState;
                    ++Stats.SynthesizedBarriers;
                }
            } else {
                const int32 Idx = static_cast<int32>(Access.ResourceIndex);
                FBufferNode& Buf = Buffers[Idx];
                if (Buf.FirstPassOrder < 0) {
                    Buf.FirstPassOrder = Order;
                }
                Buf.LastPassOrder = Order;

                if (BufStates[Idx] != Access.RequiredState) {
                    FRHIBarrier Barrier;
                    Barrier.Buffer = Buf.bImported ? Buf.ImportedPtr : nullptr;
                    Barrier.Before = BufStates[Idx];
                    Barrier.After = Access.RequiredState;
                    Pass.PreBarriers.Add(Barrier);
                    BufStates[Idx] = Access.RequiredState;
                    ++Stats.SynthesizedBarriers;
                }
            }
        }
    }

    for (int32 I = 0; I < Textures.Num(); ++I) {
        if (Textures[I].bImported && Textures[I].FinalState != EResourceState::Undefined &&
            TexStates[I] != Textures[I].FinalState) {
            FRHIBarrier Barrier;
            Barrier.Texture = Textures[I].ImportedPtr;
            Barrier.Before = TexStates[I];
            Barrier.After = Textures[I].FinalState;
            FinalBarriers.Add(Barrier);
            ++Stats.SynthesizedBarriers;
        }
    }

    for (int32 I = 0; I < Buffers.Num(); ++I) {
        if (Buffers[I].bImported && Buffers[I].FinalState != EResourceState::Undefined &&
            BufStates[I] != Buffers[I].FinalState) {
            FRHIBarrier Barrier;
            Barrier.Buffer = Buffers[I].ImportedPtr;
            Barrier.Before = BufStates[I];
            Barrier.After = Buffers[I].FinalState;
            FinalBarriers.Add(Barrier);
            ++Stats.SynthesizedBarriers;
        }
    }

    ComputeAliasing();
    bCompiled = true;
    return true;
}

void FRenderGraph::ComputeAliasing() {
    TArray<FMemoryInterval> PlacedTexIntervals;
    TArray<FMemoryInterval> PlacedBufIntervals;
    uint64 TexPeakBytes = 0;
    uint64 BufPeakBytes = 0;

    // Pool index 0 = transient textures, pool index 1 = transient buffers.
    for (int32 I = 0; I < Textures.Num(); ++I) {
        FTextureNode& Tex = Textures[I];
        if (Tex.bImported || Tex.FirstPassOrder < 0) {
            continue;
        }
        const uint32 FirstP = static_cast<uint32>(Tex.FirstPassOrder);
        const uint32 LastP = static_cast<uint32>(Tex.LastPassOrder);
        const uint64 Offset = FindFirstFitOffset(PlacedTexIntervals, FirstP, LastP, Tex.SizeBytes, 256);

        FMemoryInterval Interval;
        Interval.FirstPass = FirstP;
        Interval.LastPass = LastP;
        Interval.Offset = Offset;
        Interval.Size = Tex.SizeBytes;
        PlacedTexIntervals.Add(Interval);

        if (Offset + Tex.SizeBytes > TexPeakBytes) {
            TexPeakBytes = Offset + Tex.SizeBytes;
        }

        FRGTransientAllocationInfo Info;
        Info.Name = Tex.Name;
        Info.bIsTexture = true;
        Info.FirstPassIndex = FirstP;
        Info.LastPassIndex = LastP;
        Info.AliasPoolIndex = 0;
        Info.OffsetBytes = Offset;
        Info.SizeBytes = Tex.SizeBytes;
        Tex.TransientAllocIndex = TransientAllocations.Num();
        TransientAllocations.Add(std::move(Info));

        ++Stats.TransientResourceCount;
        Stats.UnaliasedTransientBytes += Tex.SizeBytes;
    }

    for (int32 I = 0; I < Buffers.Num(); ++I) {
        FBufferNode& Buf = Buffers[I];
        if (Buf.bImported || Buf.FirstPassOrder < 0) {
            continue;
        }
        const uint32 FirstP = static_cast<uint32>(Buf.FirstPassOrder);
        const uint32 LastP = static_cast<uint32>(Buf.LastPassOrder);
        const uint64 Offset = FindFirstFitOffset(PlacedBufIntervals, FirstP, LastP, Buf.SizeBytes, 256);

        FMemoryInterval Interval;
        Interval.FirstPass = FirstP;
        Interval.LastPass = LastP;
        Interval.Offset = Offset;
        Interval.Size = Buf.SizeBytes;
        PlacedBufIntervals.Add(Interval);

        if (Offset + Buf.SizeBytes > BufPeakBytes) {
            BufPeakBytes = Offset + Buf.SizeBytes;
        }

        FRGTransientAllocationInfo Info;
        Info.Name = Buf.Name;
        Info.bIsTexture = false;
        Info.FirstPassIndex = FirstP;
        Info.LastPassIndex = LastP;
        Info.AliasPoolIndex = 1;
        Info.OffsetBytes = Offset;
        Info.SizeBytes = Buf.SizeBytes;
        Buf.TransientAllocIndex = TransientAllocations.Num();
        TransientAllocations.Add(std::move(Info));

        ++Stats.TransientResourceCount;
        Stats.UnaliasedTransientBytes += Buf.SizeBytes;
    }

    Stats.AliasedTransientBytes = TexPeakBytes + BufPeakBytes;
    Stats.AliasPoolCount = (TexPeakBytes > 0 ? 1u : 0u) + (BufPeakBytes > 0 ? 1u : 0u);
}

bool FRenderGraph::Execute(IRHIDevice& Device, IRHICommandList& CommandList) {
    if (!bCompiled && !Compile()) {
        return false;
    }

    // Allocate or alias transient resources before executing passes.
    for (int32 I = 0; I < Textures.Num(); ++I) {
        FTextureNode& Tex = Textures[I];
        if (Tex.bImported || Tex.FirstPassOrder < 0) {
            continue;
        }
        IRHITexture* Reused = nullptr;
        for (int32 Prev = 0; Prev < I; ++Prev) {
            const FTextureNode& Candidate = Textures[Prev];
            if (Candidate.bImported || Candidate.FirstPassOrder < 0) {
                continue;
            }
            if (!IntervalsOverlap(static_cast<uint32>(Tex.FirstPassOrder),
                                  static_cast<uint32>(Tex.LastPassOrder),
                                  static_cast<uint32>(Candidate.FirstPassOrder),
                                  static_cast<uint32>(Candidate.LastPassOrder)) &&
                SameTransientTextureLayout(Tex.Desc, Candidate.Desc)) {
                Reused = Candidate.OwnedTransient ? Candidate.OwnedTransient.get()
                                                  : Candidate.AliasTarget;
                if (Reused != nullptr) {
                    break;
                }
            }
        }
        if (Reused != nullptr) {
            Tex.AliasTarget = Reused;
        } else {
            Tex.OwnedTransient = Device.CreateTexture(Tex.Desc);
            if (!Tex.OwnedTransient) {
                LOG(LogRHI, Error, "RenderGraph failed to allocate transient texture '%s'",
                    Tex.Name.c_str());
                return false;
            }
        }
    }

    for (int32 I = 0; I < Buffers.Num(); ++I) {
        FBufferNode& Buf = Buffers[I];
        if (Buf.bImported || Buf.FirstPassOrder < 0) {
            continue;
        }
        IRHIBuffer* Reused = nullptr;
        for (int32 Prev = 0; Prev < I; ++Prev) {
            const FBufferNode& Candidate = Buffers[Prev];
            if (Candidate.bImported || Candidate.FirstPassOrder < 0) {
                continue;
            }
            if (!IntervalsOverlap(static_cast<uint32>(Buf.FirstPassOrder),
                                  static_cast<uint32>(Buf.LastPassOrder),
                                  static_cast<uint32>(Candidate.FirstPassOrder),
                                  static_cast<uint32>(Candidate.LastPassOrder)) &&
                SameTransientBufferLayout(Buf.Desc, Candidate.Desc)) {
                Reused = Candidate.OwnedTransient ? Candidate.OwnedTransient.get()
                                                  : Candidate.AliasTarget;
                if (Reused != nullptr) {
                    break;
                }
            }
        }
        if (Reused != nullptr) {
            Buf.AliasTarget = Reused;
        } else {
            Buf.OwnedTransient = Device.CreateBuffer(Buf.Desc);
            if (!Buf.OwnedTransient) {
                LOG(LogRHI, Error, "RenderGraph failed to allocate transient buffer '%s'",
                    Buf.Name.c_str());
                return false;
            }
        }
    }

    // Track per-resource state during execution so transient resources resolve cleanly.
    TArray<EResourceState> TexStates;
    TexStates.SetNum(Textures.Num());
    for (int32 I = 0; I < Textures.Num(); ++I) {
        TexStates[I] = Textures[I].bImported ? Textures[I].InitialState : EResourceState::Undefined;
    }
    TArray<EResourceState> BufStates;
    BufStates.SetNum(Buffers.Num());
    for (int32 I = 0; I < Buffers.Num(); ++I) {
        BufStates[I] = Buffers[I].bImported ? Buffers[I].InitialState : EResourceState::Undefined;
    }

    FRGPassContext Context(*this);
    for (int32 Order = 0; Order < SortedPassIndices.Num(); ++Order) {
        const FPassNode& Pass = Passes[static_cast<int32>(SortedPassIndices[Order])];
        CommandList.BeginDebugMarker(Pass.Name.c_str());

        TArray<FRHIBarrier> Barriers;
        for (int32 A = 0; A < Pass.Accesses.Num(); ++A) {
            const FResourceAccess& Access = Pass.Accesses[A];
            if (Access.bIsTexture) {
                const int32 Idx = static_cast<int32>(Access.ResourceIndex);
                if (TexStates[Idx] != Access.RequiredState) {
                    FRHIBarrier Barrier;
                    Barrier.Texture = ResolveTexture(Access.ResourceIndex);
                    Barrier.Before = TexStates[Idx];
                    Barrier.After = Access.RequiredState;
                    if (Barrier.Texture != nullptr) {
                        Barriers.Add(Barrier);
                    }
                    TexStates[Idx] = Access.RequiredState;
                }
            } else {
                const int32 Idx = static_cast<int32>(Access.ResourceIndex);
                if (BufStates[Idx] != Access.RequiredState) {
                    FRHIBarrier Barrier;
                    Barrier.Buffer = ResolveBuffer(Access.ResourceIndex);
                    Barrier.Before = BufStates[Idx];
                    Barrier.After = Access.RequiredState;
                    if (Barrier.Buffer != nullptr) {
                        Barriers.Add(Barrier);
                    }
                    BufStates[Idx] = Access.RequiredState;
                }
            }
        }

        if (Barriers.Num() > 0) {
            CommandList.ResourceBarrier(Barriers.GetData(), static_cast<uint32>(Barriers.Num()));
        }

        if (Pass.Execute) {
            Pass.Execute(Context, CommandList);
        }
        CommandList.EndDebugMarker();
    }

    if (FinalBarriers.Num() > 0) {
        CommandList.ResourceBarrier(FinalBarriers.GetData(),
                                    static_cast<uint32>(FinalBarriers.Num()));
    }

    return true;
}

const FRGTransientAllocationInfo* FRenderGraph::FindTransientAllocation(
    FRGTextureHandle Handle) const {
    if (Handle.Index >= static_cast<uint32>(Textures.Num())) {
        return nullptr;
    }
    const int32 AllocIdx = Textures[static_cast<int32>(Handle.Index)].TransientAllocIndex;
    if (AllocIdx < 0 || AllocIdx >= TransientAllocations.Num()) {
        return nullptr;
    }
    return &TransientAllocations[AllocIdx];
}

const FRGTransientAllocationInfo* FRenderGraph::FindTransientAllocation(
    FRGBufferHandle Handle) const {
    if (Handle.Index >= static_cast<uint32>(Buffers.Num())) {
        return nullptr;
    }
    const int32 AllocIdx = Buffers[static_cast<int32>(Handle.Index)].TransientAllocIndex;
    if (AllocIdx < 0 || AllocIdx >= TransientAllocations.Num()) {
        return nullptr;
    }
    return &TransientAllocations[AllocIdx];
}

IRHITexture* FRenderGraph::ResolveTexture(uint32 Index) const {
    if (Index >= static_cast<uint32>(Textures.Num())) {
        return nullptr;
    }
    const FTextureNode& Node = Textures[static_cast<int32>(Index)];
    if (Node.bImported) {
        return Node.ImportedPtr;
    }
    if (Node.OwnedTransient) {
        return Node.OwnedTransient.get();
    }
    return Node.AliasTarget;
}

IRHIBuffer* FRenderGraph::ResolveBuffer(uint32 Index) const {
    if (Index >= static_cast<uint32>(Buffers.Num())) {
        return nullptr;
    }
    const FBufferNode& Node = Buffers[static_cast<int32>(Index)];
    if (Node.bImported) {
        return Node.ImportedPtr;
    }
    if (Node.OwnedTransient) {
        return Node.OwnedTransient.get();
    }
    return Node.AliasTarget;
}
