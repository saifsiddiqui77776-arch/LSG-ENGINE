// LSGCoreBench: micro-benchmarks of LCore. Writes a Markdown table to stdout and, with
// --out=<file>, to a file. Build it in Release mode; numbers from a Debug build mean nothing.
//
//   LSGCoreBench [--out=<file>] [--filter=<text>] [--quick]
//
// Every benchmark runs its body several times and reports the best run, in nanoseconds per
// operation, which is the least noisy number on a shared CI machine or a phone.

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <thread>
#include <vector>

#include "CommandLine.h"
#include "Config/ConfigFile.h"
#include "Console/ConsoleManager.h"
#include "Containers/Array.h"
#include "Containers/LString.h"
#include "Containers/Map.h"
#include "Containers/Set.h"
#include "Containers/SparseArray.h"
#include "Delegates.h"
#include "Files/AsyncFileIO.h"
#include "Files/PlatformFile.h"
#include "Files/VirtualFileSystem.h"
#include "Jobs/JobSystem.h"
#include "Math/Matrix.h"
#include "Math/Quat.h"
#include "Math/Vector.h"
#include "Memory/FrameAllocator.h"
#include "Memory/LMalloc.h"
#include "Memory/LinearAllocator.h"
#include "Memory/PoolAllocator.h"
#include "Name.h"

namespace {

using Clock = std::chrono::steady_clock;

template <typename T>
inline void KeepAlive(const T& Value) {
    asm volatile("" : : "g"(&Value) : "memory");
}

struct FResult {
    std::string Group;
    std::string Name;
    double NsPerOp = 0.0;
    int64 OpsPerRun = 0;
    int Runs = 0;
};

struct FOptions {
    std::string OutFile;
    std::string Filter;
    bool bQuick = false;
};

std::vector<FResult> GResults;
FOptions GOptions;

/** Runs Body(Count) several times; Body must perform exactly Count operations. */
template <typename Fn>
void Bench(const char* Group, const char* Name, int64 Count, Fn Body) {
    const std::string Full = std::string(Group) + "/" + Name;
    if (!GOptions.Filter.empty() && Full.find(GOptions.Filter) == std::string::npos) {
        return;
    }
    if (GOptions.bQuick) {
        Count = std::max<int64>(1, Count / 10);
    }
    const int Runs = GOptions.bQuick ? 3 : 7;
    Body(std::max<int64>(1, Count / 10));  // warm-up
    double Best = 1e300;
    for (int Run = 0; Run < Runs; ++Run) {
        const auto Start = Clock::now();
        Body(Count);
        const auto End = Clock::now();
        const double Ns = std::chrono::duration<double, std::nano>(End - Start).count() / static_cast<double>(Count);
        Best = std::min(Best, Ns);
    }
    GResults.push_back({Group, Name, Best, Count, Runs});
    std::fprintf(stderr, "  %-10s %-34s %10.2f ns/op\n", Group, Name, Best);
}

// ---- Containers ------------------------------------------------------------------------------

void BenchContainers() {
    Bench("Array", "TArray<int32>::Add", 1000000, [](int64 N) {
        TArray<int32> Array;
        for (int64 I = 0; I < N; ++I) {
            Array.Add(static_cast<int32>(I));
        }
        KeepAlive(Array);
    });
    Bench("Array", "TArray<int32>::Add (Reserve)", 1000000, [](int64 N) {
        TArray<int32> Array;
        Array.Reserve(static_cast<int32>(N));
        for (int64 I = 0; I < N; ++I) {
            Array.Add(static_cast<int32>(I));
        }
        KeepAlive(Array);
    });
    {
        TArray<int32> Source;
        for (int32 I = 0; I < 1000000; ++I) {
            Source.Add(I);
        }
        Bench("Array", "TArray<int32> iterate+sum", 1000000, [&Source](int64 N) {
            int64 Sum = 0;
            for (int64 Done = 0; Done < N; Done += Source.Num()) {
                for (const int32 Value : Source) {
                    Sum += Value;
                }
            }
            KeepAlive(Sum);
        });
    }
    Bench("Array", "TArray<uint8>::SetNum(1 MiB)", 20, [](int64 N) {
        for (int64 I = 0; I < N; ++I) {
            TArray<uint8> Bytes;
            Bytes.SetNum(1024 * 1024);
            KeepAlive(Bytes);
        }
    });
    Bench("Map", "TMap<int32,int32>::Add", 200000, [](int64 N) {
        TMap<int32, int32> Map;
        for (int64 I = 0; I < N; ++I) {
            Map.Add(static_cast<int32>(I), static_cast<int32>(I));
        }
        KeepAlive(Map);
    });
    {
        TMap<int32, int32> Map;
        for (int32 I = 0; I < 100000; ++I) {
            Map.Add(I, I);
        }
        Bench("Map", "TMap<int32,int32>::Find", 1000000, [&Map](int64 N) {
            int64 Sum = 0;
            for (int64 I = 0; I < N; ++I) {
                if (const int32* Found = Map.Find(static_cast<int32>(I % 100000))) {
                    Sum += *Found;
                }
            }
            KeepAlive(Sum);
        });
    }
    Bench("Set", "TSet<int32>::Add", 200000, [](int64 N) {
        TSet<int32> Set;
        for (int64 I = 0; I < N; ++I) {
            Set.Add(static_cast<int32>(I));
        }
        KeepAlive(Set);
    });
    Bench("SparseArray", "TSparseArray<int32> Add+Remove", 200000, [](int64 N) {
        TSparseArray<int32> Array;
        for (int64 I = 0; I < N; ++I) {
            const int32 Index = Array.Add(static_cast<int32>(I));
            if ((I & 1) != 0) {
                Array.RemoveAt(Index);
            }
        }
        KeepAlive(Array);
    });
}

// ---- Strings and names -----------------------------------------------------------------------

void BenchStrings() {
    Bench("String", "LString concat (short)", 500000, [](int64 N) {
        for (int64 I = 0; I < N; ++I) {
            LString Text = LString("Hello") + " " + "World";
            KeepAlive(Text);
        }
    });
    Bench("String", "LString::Printf", 300000, [](int64 N) {
        for (int64 I = 0; I < N; ++I) {
            LString Text = LString::Printf("Actor_%d at %.2f", static_cast<int>(I), 1.5);
            KeepAlive(Text);
        }
    });
    {
        const LString Csv = "alpha,beta,gamma,delta,epsilon,zeta,eta,theta";
        Bench("String", "LString::Split (8 parts)", 100000, [&Csv](int64 N) {
            for (int64 I = 0; I < N; ++I) {
                TArray<LString> Parts = Csv.Split(",");
                KeepAlive(Parts);
            }
        });
    }
    {
        const LName Existing("BenchmarkNameAlreadyInterned");
        KeepAlive(Existing);
        Bench("Name", "LName(const char*) existing", 1000000, [](int64 N) {
            for (int64 I = 0; I < N; ++I) {
                LName Name("BenchmarkNameAlreadyInterned");
                KeepAlive(Name);
            }
        });
    }
}

// ---- Math ------------------------------------------------------------------------------------

void BenchMath() {
    Bench("Math", "FVector dot+cross+add", 5000000, [](int64 N) {
        FVector A(1.0f, 2.0f, 3.0f);
        const FVector B(0.5f, -1.0f, 2.0f);
        float Sum = 0.0f;
        for (int64 I = 0; I < N; ++I) {
            Sum += A.Dot(B);
            A = A.Cross(B) * 0.001f + A;
        }
        KeepAlive(Sum);
        KeepAlive(A);
    });
    Bench("Math", "FMatrix multiply", 2000000, [](int64 N) {
        FMatrix A = FMatrix::MakeTranslation(FVector(1.0f, 2.0f, 3.0f));
        const FMatrix B = FMatrix::MakeRotation(FQuat::FromAxisAngle(FVector(0.0f, 0.0f, 1.0f), 0.01f));
        for (int64 I = 0; I < N; ++I) {
            A = A * B;
        }
        KeepAlive(A);
    });
    Bench("Math", "FMatrix::TransformPosition", 5000000, [](int64 N) {
        const FMatrix M = FMatrix::MakeRotation(FQuat::FromAxisAngle(FVector(0.0f, 1.0f, 0.0f), 0.7f));
        FVector P(1.0f, 2.0f, 3.0f);
        for (int64 I = 0; I < N; ++I) {
            P = M.TransformPosition(P);
        }
        KeepAlive(P);
    });
    Bench("Math", "FQuat multiply+RotateVector", 5000000, [](int64 N) {
        FQuat Q = FQuat::FromAxisAngle(FVector(0.0f, 0.0f, 1.0f), 0.1f);
        const FQuat Step = FQuat::FromAxisAngle(FVector(1.0f, 0.0f, 0.0f), 0.01f);
        const FVector Base(1.0f, 0.0f, 0.0f);
        float Sum = 0.0f;
        for (int64 I = 0; I < N; ++I) {
            Q = Q * Step;
            if ((I & 255) == 255) {
                Q.Normalize();  // keeps the length at 1, otherwise values drift
            }
            Sum += Q.RotateVector(Base).X;
        }
        KeepAlive(Sum);
        KeepAlive(Q);
    });
}

// ---- Memory ----------------------------------------------------------------------------------

void BenchMemory() {
    Bench("Memory", "std::malloc+free (64 B)", 2000000, [](int64 N) {
        for (int64 I = 0; I < N; ++I) {
            void* P = std::malloc(64);
            KeepAlive(P);
            std::free(P);
        }
    });
    Bench("Memory", "FMemory::Malloc+Free (64 B)", 2000000, [](int64 N) {
        for (int64 I = 0; I < N; ++I) {
            void* P = FMemory::Malloc(64);
            KeepAlive(P);
            FMemory::Free(P);
        }
    });
    Bench("Memory", "FPoolAllocator Alloc+Free (64 B)", 2000000, [](int64 N) {
        FPoolAllocator Pool(64);
        for (int64 I = 0; I < N; ++I) {
            void* P = Pool.Alloc();
            KeepAlive(P);
            Pool.Free(P);
        }
    });
    Bench("Memory", "FLinearAllocator Alloc (64 B)", 2000000, [](int64 N) {
        FLinearAllocator Linear(64 * 1024);
        for (int64 I = 0; I < N; ++I) {
            void* P = Linear.Alloc(64);
            if (P == nullptr) {
                Linear.Reset();
                P = Linear.Alloc(64);
            }
            KeepAlive(P);
        }
    });
    Bench("Memory", "FFrameAllocator Alloc (64 B)", 2000000, [](int64 N) {
        FFrameAllocator Frame;
        for (int64 I = 0; I < N; ++I) {
            void* P = Frame.Alloc(64);
            KeepAlive(P);
            if ((I & 4095) == 4095) {
                Frame.NewFrame();
            }
        }
    });
}

// ---- Delegates -------------------------------------------------------------------------------

void BenchDelegates() {
    TMulticastDelegate<void(int32)> Event;
    int64 Sum = 0;
    for (int Index = 0; Index < 4; ++Index) {
        Event.AddLambda([&Sum](int32 Value) { Sum += Value; });
    }
    Bench("Delegate", "Multicast Broadcast (4 listeners)", 2000000, [&Event](int64 N) {
        for (int64 I = 0; I < N; ++I) {
            Event.Broadcast(static_cast<int32>(I));
        }
    });
    KeepAlive(Sum);
}

// ---- Jobs ------------------------------------------------------------------------------------

void BenchJobs() {
    FJobSystem Jobs;
    std::fprintf(stderr, "  (job system: %d performance + %d efficiency workers)\n", Jobs.GetNumPerformanceWorkers(),
                 Jobs.GetNumEfficiencyWorkers());
    Bench("Jobs", "Schedule+WaitForAll (empty job)", 100000, [&Jobs](int64 N) {
        for (int64 I = 0; I < N; ++I) {
            Jobs.Schedule([] {});
        }
        Jobs.WaitForAll();
    });
    Bench("Jobs", "Schedule+Wait one job (latency)", 20000, [&Jobs](int64 N) {
        for (int64 I = 0; I < N; ++I) {
            Jobs.Schedule([] {}).Wait();
        }
    });
    {
        std::vector<float> Data(1 << 20, 1.0f);
        Bench("Jobs", "ParallelFor 1M elements (sqrt)", 1 << 20, [&Jobs, &Data](int64 N) {
            Jobs.ParallelFor(static_cast<int32>(N), [&Data](int32 Index) {
                Data[static_cast<std::size_t>(Index)] = std::sqrt(Data[static_cast<std::size_t>(Index)] + 1.0f);
            }, 4096);
        });
        KeepAlive(Data);
    }
}

// ---- Files -----------------------------------------------------------------------------------

void BenchFiles() {
    FVirtualFileSystem Vfs;
    auto Memory = MakeShared<FMemoryMountProvider>();
    {
        TArray<uint8> Block;
        Block.SetNum(4096);
        Memory->AddFile("/Data/block.bin", Block.GetData(), Block.Num());
    }
    Vfs.Mount("/Game", Memory);
    Bench("Files", "VFS ReadAll memory mount (4 KiB)", 200000, [&Vfs](int64 N) {
        TArray<uint8> Out;
        for (int64 I = 0; I < N; ++I) {
            Vfs.ReadAll("/Game/Data/block.bin", Out);
        }
        KeepAlive(Out);
    });
    Bench("Files", "FVfsPath::Normalize", 1000000, [](int64 N) {
        LString Out;
        for (int64 I = 0; I < N; ++I) {
            FVfsPath::Normalize("/Game/Maps/../Maps/./Level01/Level01.lmap", Out);
        }
        KeepAlive(Out);
    });

    const LString Dir = FPlatformFile::CombinePaths(FPlatformFile::GetTempDirectory(),
                                                    "lsgbench_" + LString::FromInt(static_cast<int64>(std::time(nullptr))));
    FPlatformFile::CreateDirectory(Dir);
    TArray<uint8> Megabyte;
    Megabyte.SetNum(1024 * 1024);
    for (int32 I = 0; I < Megabyte.Num(); ++I) {
        Megabyte[I] = static_cast<uint8>(I * 31);
    }
    const LString Path = FPlatformFile::CombinePaths(Dir, "1mb.bin");
    Bench("Files", "FPlatformFile::WriteFile 1 MiB (fsync)", 10, [&](int64 N) {
        for (int64 I = 0; I < N; ++I) {
            FPlatformFile::WriteFile(Path, Megabyte);
        }
    });
    Bench("Files", "FPlatformFile::ReadFile 1 MiB", 50, [&](int64 N) {
        TArray<uint8> Out;
        for (int64 I = 0; I < N; ++I) {
            FPlatformFile::ReadFile(Path, Out);
        }
        KeepAlive(Out);
    });
    {
        FVirtualFileSystem DiskVfs;
        DiskVfs.MountDirectory("/Disk", Dir, true);
        FAsyncFileIO IO(DiskVfs, 2);
        Bench("Files", "FAsyncFileIO ReadAsync 1 MiB (queue+wait)", 50, [&IO](int64 N) {
            for (int64 I = 0; I < N; ++I) {
                IO.ReadAsync("/Disk/1mb.bin")->Wait();
            }
        });
    }
    FPlatformFile::RemoveDirectory(Dir, true);
}

// ---- Config and console ----------------------------------------------------------------------

void BenchConfig() {
    LString Text;
    for (int Section = 0; Section < 20; ++Section) {
        Text += "[Section" + LString::FromInt(Section) + "]\n";
        for (int Key = 0; Key < 50; ++Key) {
            Text += "Key" + LString::FromInt(Key) + "=Value" + LString::FromInt(Key) + "\n";
        }
    }
    Bench("Config", "FConfigFile::ApplyText (1000 keys)", 20, [&Text](int64 N) {
        for (int64 I = 0; I < N; ++I) {
            FConfigFile File;
            File.ApplyText(Text);
            KeepAlive(File);
        }
    });
    FConfigFile File;
    File.ApplyText(Text);
    Bench("Config", "FConfigFile::GetInt (lookup)", 1000000, [&File](int64 N) {
        int32 Value = 0;
        for (int64 I = 0; I < N; ++I) {
            File.GetInt("Section10", "Key25", Value);
        }
        KeepAlive(Value);
    });
    Bench("Config", "FConfigFile::ToText (1000 keys)", 20, [&File](int64 N) {
        for (int64 I = 0; I < N; ++I) {
            LString Out = File.ToText();
            KeepAlive(Out);
        }
    });

    TConsoleVariable<int32> IntVar("bench.int", 5, "benchmark variable");
    TConsoleVariable<float> FloatVar("bench.float", 1.5f, "benchmark variable");
    Bench("Console", "TConsoleVariable<int32> read", 20000000, [&IntVar](int64 N) {
        int64 Sum = 0;
        for (int64 I = 0; I < N; ++I) {
            Sum += IntVar.Get();
        }
        KeepAlive(Sum);
    });
    Bench("Console", "TConsoleVariable<float>::Set", 1000000, [&FloatVar](int64 N) {
        for (int64 I = 0; I < N; ++I) {
            FloatVar.SetValue(static_cast<float>(I & 255));
        }
    });
    Bench("Console", "FConsoleManager::Execute \"bench.int 7\"", 200000, [](int64 N) {
        FConsoleManager& Console = FConsoleManager::Get();
        for (int64 I = 0; I < N; ++I) {
            Console.Execute("bench.int 7");
        }
    });
    Bench("Console", "FConsoleManager::FindVariable", 2000000, [](int64 N) {
        FConsoleManager& Console = FConsoleManager::Get();
        for (int64 I = 0; I < N; ++I) {
            FConsoleVariable* Variable = Console.FindVariable("Bench.Int");
            KeepAlive(Variable);
        }
    });
    Bench("CommandLine", "FCommandLine::Parse (8 options)", 100000, [](int64 N) {
        FCommandLine Line;
        for (int64 I = 0; I < N; ++I) {
            Line.Parse(LString("-Windowed -MaxFps=60 -Map=/Game/Start -CVars=a=1,b=2 -Verbose -Seed=42 -Log=\"x y\" start.lmap"));
        }
        KeepAlive(Line);
    });
}

// ---- Report ----------------------------------------------------------------------------------

std::string BuildReport() {
    std::string Out;
    char Line[512];
    Out += "# LSGCore benchmark log\n\n";
#if defined(__aarch64__)
    const char* Arch = "arm64";
#elif defined(__x86_64__)
    const char* Arch = "x86_64";
#else
    const char* Arch = "unknown";
#endif
#if defined(__ANDROID__)
    const char* Os = "Android";
#elif defined(__linux__)
    const char* Os = "Linux";
#else
    const char* Os = "unknown";
#endif
#ifdef NDEBUG
    const char* Mode = "Release (NDEBUG)";
#else
    const char* Mode = "NOT optimized (no NDEBUG) - numbers are not meaningful";
#endif
    const FCpuTopology Topology = FCpuTopology::Detect();
    std::snprintf(Line, sizeof(Line),
                  "- Date: %s\n- Platform: %s %s\n- Build: %s\n- Hardware threads: %u (CPU topology: %d performance, %d efficiency)\n"
                  "- Method: best of %d runs, nanoseconds per operation (lower is better)\n\n",
                  __DATE__, Os, Arch, Mode, std::thread::hardware_concurrency(), Topology.NumPerformanceCores(),
                  Topology.NumEfficiencyCores(), GOptions.bQuick ? 3 : 7);
    Out += Line;
    Out += "| Group | Benchmark | ns/op | ops per run |\n|---|---|---:|---:|\n";
    for (const FResult& Result : GResults) {
        std::snprintf(Line, sizeof(Line), "| %s | %s | %.2f | %lld |\n", Result.Group.c_str(), Result.Name.c_str(),
                      Result.NsPerOp, static_cast<long long>(Result.OpsPerRun));
        Out += Line;
    }
    return Out;
}

}  // namespace

int main(int Argc, char** Argv) {
    for (int Index = 1; Index < Argc; ++Index) {
        const std::string Arg = Argv[Index];
        if (Arg.rfind("--out=", 0) == 0) {
            GOptions.OutFile = Arg.substr(6);
        } else if (Arg.rfind("--filter=", 0) == 0) {
            GOptions.Filter = Arg.substr(9);
        } else if (Arg == "--quick") {
            GOptions.bQuick = true;
        } else {
            std::fprintf(stderr, "Unknown argument: %s\nUsage: LSGCoreBench [--out=<file>] [--filter=<text>] [--quick]\n",
                         Argv[Index]);
            return 2;
        }
    }
    std::fprintf(stderr, "LSGCoreBench\n");
    BenchContainers();
    BenchStrings();
    BenchMath();
    BenchMemory();
    BenchDelegates();
    BenchJobs();
    BenchFiles();
    BenchConfig();

    const std::string Report = BuildReport();
    std::fputs(Report.c_str(), stdout);
    if (!GOptions.OutFile.empty()) {
        std::FILE* File = std::fopen(GOptions.OutFile.c_str(), "wb");
        if (File == nullptr) {
            std::fprintf(stderr, "Cannot write %s\n", GOptions.OutFile.c_str());
            return 1;
        }
        std::fwrite(Report.data(), 1, Report.size(), File);
        std::fclose(File);
    }
    return 0;
}
