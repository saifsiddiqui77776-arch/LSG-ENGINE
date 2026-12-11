#include "VulkanDevice.h"

#include <cstring>

#include "Files/PlatformFile.h"
#include "Logging.h"
#include "VulkanCommandList.h"
#include "VulkanResources.h"
#include "VulkanSwapchain.h"

namespace {

constexpr uint32 kPipelineCacheMagic = 0x4347534Cu;  // "LSGC"
constexpr uint32 kPipelineCacheVersion = 3u;
constexpr uint64 kMaxPipelineCacheBytes = 64u * 1024u * 1024u;

struct FPipelineCacheFileHeader {
    uint32 Magic = kPipelineCacheMagic;
    uint32 Version = kPipelineCacheVersion;
    uint32 VendorId = 0;
    uint32 DeviceId = 0;
    uint32 DriverVersion = 0;
    uint32 PointerSize = sizeof(void*);
    uint32 Validation = 0;
    uint8 PipelineCacheUUID[VK_UUID_SIZE] = {};
    uint32 DataSize = 0;
    uint32 DataHash = 0;
};

uint32 CacheDataHash(const uint8* Bytes, size_t Count) {
    uint32 Hash = 2166136261u;
    for (size_t I = 0; I < Count; ++I) Hash = (Hash ^ Bytes[I]) * 16777619u;
    return Hash;
}

VKAPI_ATTR VkBool32 VKAPI_CALL VulkanDebugCallback(
    VkDebugUtilsMessageSeverityFlagBitsEXT Severity, VkDebugUtilsMessageTypeFlagsEXT,
    const VkDebugUtilsMessengerCallbackDataEXT* CallbackData, void* UserData) {
    auto* Dev = static_cast<FVulkanDevice*>(UserData);
    const char* Msg = (CallbackData != nullptr && CallbackData->pMessage != nullptr)
                          ? CallbackData->pMessage
                          : "Unknown Vulkan validation message";
    if ((Severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) != 0) {
        if (Dev != nullptr) {
            Dev->IncrementValidationErrors();
        }
        LOG(LogRHI, Error, "[VulkanValidation] %s", Msg);
    } else if ((Severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) != 0) {
        LOG(LogRHI, Warning, "[VulkanValidation] %s", Msg);
    } else {
        LOG(LogRHI, Log, "[VulkanValidation] %s", Msg);
    }
    return VK_FALSE;
}

bool HasExtension(const TArray<VkExtensionProperties>& List, const char* Name) {
    for (int32 I = 0; I < List.Num(); ++I) {
        if (std::strcmp(List[I].extensionName, Name) == 0) {
            return true;
        }
    }
    return false;
}

bool HasLayer(const TArray<VkLayerProperties>& List, const char* Name) {
    for (int32 I = 0; I < List.Num(); ++I) {
        if (std::strcmp(List[I].layerName, Name) == 0) {
            return true;
        }
    }
    return false;
}

VkFilter ToVkFilter(EFilterMode Mode) {
    return Mode == EFilterMode::Nearest ? VK_FILTER_NEAREST : VK_FILTER_LINEAR;
}

VkSamplerMipmapMode ToVkMipFilter(EFilterMode Mode) {
    return Mode == EFilterMode::Nearest ? VK_SAMPLER_MIPMAP_MODE_NEAREST
                                        : VK_SAMPLER_MIPMAP_MODE_LINEAR;
}

VkSamplerAddressMode ToVkAddressMode(EAddressMode Mode) {
    switch (Mode) {
        case EAddressMode::ClampToEdge:
            return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        case EAddressMode::MirroredRepeat:
            return VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT;
        case EAddressMode::Repeat:
        default:
            return VK_SAMPLER_ADDRESS_MODE_REPEAT;
    }
}

VkShaderStageFlagBits ToVkShaderStage(EShaderStage Stage) {
    switch (Stage) {
        case EShaderStage::Fragment:
            return VK_SHADER_STAGE_FRAGMENT_BIT;
        case EShaderStage::Compute:
            return VK_SHADER_STAGE_COMPUTE_BIT;
        case EShaderStage::Vertex:
        default:
            return VK_SHADER_STAGE_VERTEX_BIT;
    }
}

VkShaderStageFlags ToVkStageFlags(EShaderStageFlags Flags) {
    VkShaderStageFlags Out = 0;
    if (HasFlag(Flags, EShaderStageFlags::Vertex)) {
        Out |= VK_SHADER_STAGE_VERTEX_BIT;
    }
    if (HasFlag(Flags, EShaderStageFlags::Fragment)) {
        Out |= VK_SHADER_STAGE_FRAGMENT_BIT;
    }
    if (HasFlag(Flags, EShaderStageFlags::Compute)) {
        Out |= VK_SHADER_STAGE_COMPUTE_BIT;
    }
    return Out;
}

VkDescriptorType ToVkDescriptorType(EDescriptorType Type) {
    switch (Type) {
        case EDescriptorType::CombinedImageSampler:
            return VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        case EDescriptorType::StorageBuffer:
            return VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        case EDescriptorType::UniformBuffer:
        default:
            return VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    }
}

VkFormat ToVkVertexFormat(EVertexFormat Format) {
    switch (Format) {
        case EVertexFormat::Float2:
            return VK_FORMAT_R32G32_SFLOAT;
        case EVertexFormat::Float3:
            return VK_FORMAT_R32G32B32_SFLOAT;
        case EVertexFormat::Float4:
            return VK_FORMAT_R32G32B32A32_SFLOAT;
        case EVertexFormat::UByte4Norm:
            return VK_FORMAT_R8G8B8A8_UNORM;
    }
    return VK_FORMAT_R32G32B32_SFLOAT;
}

VkAttachmentLoadOp ToVkLoadOp(ELoadOp Op) {
    switch (Op) {
        case ELoadOp::Load:
            return VK_ATTACHMENT_LOAD_OP_LOAD;
        case ELoadOp::Clear:
            return VK_ATTACHMENT_LOAD_OP_CLEAR;
        case ELoadOp::DontCare:
        default:
            return VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    }
}

VkAttachmentStoreOp ToVkStoreOp(EStoreOp Op) {
    return Op == EStoreOp::Store ? VK_ATTACHMENT_STORE_OP_STORE : VK_ATTACHMENT_STORE_OP_DONT_CARE;
}

VkCompareOp ToVkCompareOp(ECompareOp Op) {
    switch (Op) {
        case ECompareOp::Never:
            return VK_COMPARE_OP_NEVER;
        case ECompareOp::Less:
            return VK_COMPARE_OP_LESS;
        case ECompareOp::Equal:
            return VK_COMPARE_OP_EQUAL;
        case ECompareOp::LessOrEqual:
            return VK_COMPARE_OP_LESS_OR_EQUAL;
        case ECompareOp::Greater:
            return VK_COMPARE_OP_GREATER;
        case ECompareOp::NotEqual:
            return VK_COMPARE_OP_NOT_EQUAL;
        case ECompareOp::GreaterOrEqual:
            return VK_COMPARE_OP_GREATER_OR_EQUAL;
        case ECompareOp::Always:
        default:
            return VK_COMPARE_OP_ALWAYS;
    }
}

VkCullModeFlags ToVkCullMode(ECullMode Mode) {
    switch (Mode) {
        case ECullMode::None:
            return VK_CULL_MODE_NONE;
        case ECullMode::Front:
            return VK_CULL_MODE_FRONT_BIT;
        case ECullMode::Back:
        default:
            return VK_CULL_MODE_BACK_BIT;
    }
}

int32 ScoreDeviceType(VkPhysicalDeviceType Type) {
    switch (Type) {
        case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU:
            return 4;
        case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU:
            return 3;
        case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU:
            return 2;
        case VK_PHYSICAL_DEVICE_TYPE_CPU:
            return 1;
        default:
            return 0;
    }
}

}  // namespace

bool FVulkanRenderPassKey::operator==(const FVulkanRenderPassKey& Other) const {
    if (DepthFormat != Other.DepthFormat || DepthLoadOp != Other.DepthLoadOp ||
        DepthStoreOp != Other.DepthStoreOp || ColorFormats.Num() != Other.ColorFormats.Num()) {
        return false;
    }
    for (int32 I = 0; I < ColorFormats.Num(); ++I) {
        if (ColorFormats[I] != Other.ColorFormats[I] || ColorLoadOps[I] != Other.ColorLoadOps[I] ||
            ColorStoreOps[I] != Other.ColorStoreOps[I]) {
            return false;
        }
    }
    return true;
}

bool FVulkanFramebufferKey::operator==(const FVulkanFramebufferKey& Other) const {
    if (RenderPass != Other.RenderPass || Width != Other.Width || Height != Other.Height ||
        Views.Num() != Other.Views.Num()) {
        return false;
    }
    for (int32 I = 0; I < Views.Num(); ++I) {
        if (Views[I] != Other.Views[I]) {
            return false;
        }
    }
    return true;
}

bool IsVulkan11Available() {
    FVulkanDispatch Vk;
    if (!Vk.LoadLibrary()) {
        return false;
    }
    uint32 ApiVersion = VK_API_VERSION_1_0;
    if (Vk.EnumerateInstanceVersion != nullptr) {
        Vk.EnumerateInstanceVersion(&ApiVersion);
    }
    if (ApiVersion < VK_API_VERSION_1_1) {
        Vk.Unload();
        return false;
    }

    VkApplicationInfo AppInfo{};
    AppInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    AppInfo.pApplicationName = "LSGProbe";
    AppInfo.apiVersion = VK_API_VERSION_1_1;

    VkInstanceCreateInfo InstInfo{};
    InstInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    InstInfo.pApplicationInfo = &AppInfo;

    VkInstance ProbeInstance = VK_NULL_HANDLE;
    if (Vk.CreateInstance(&InstInfo, nullptr, &ProbeInstance) != VK_SUCCESS) {
        Vk.Unload();
        return false;
    }
    bool bFoundDevice = false;
    if (Vk.LoadInstance(ProbeInstance)) {
        uint32 Count = 0;
        Vk.EnumeratePhysicalDevices(ProbeInstance, &Count, nullptr);
        if (Count > 0) {
            TArray<VkPhysicalDevice> Devices;
            Devices.SetNum(static_cast<int32>(Count));
            Vk.EnumeratePhysicalDevices(ProbeInstance, &Count, Devices.GetData());
            for (uint32 I = 0; I < Count; ++I) {
                VkPhysicalDeviceProperties Props{};
                Vk.GetPhysicalDeviceProperties(Devices[static_cast<int32>(I)], &Props);
                if (Props.apiVersion >= VK_API_VERSION_1_1) {
                    bFoundDevice = true;
                    break;
                }
            }
        }
        Vk.DestroyInstance(ProbeInstance, nullptr);
    }
    Vk.Unload();
    return bFoundDevice;
}

TUniquePtr<IRHIDevice> CreateVulkanRHIDevice(const FVulkanRHICreateInfo& CreateInfo) {
    auto Dev = MakeUnique<FVulkanDevice>();
    if (!Dev->Initialize(CreateInfo)) {
        return nullptr;
    }
    return Dev;
}

FVulkanDevice::~FVulkanDevice() { Shutdown(); }

bool FVulkanQueue::Submit(IRHICommandList* Commands, IRHIFence* SignalFence) {
    return Commands != nullptr && Commands->GetQueueType() == Type && Device.Submit(Commands, SignalFence);
}

bool FVulkanQueue::WaitIdle() {
    if (Device.GetDevice() == VK_NULL_HANDLE || Device.IsDeviceLost()) return false;
    const VkResult Result = Device.GetVk().QueueWaitIdle(Device.GetGraphicsQueue());
    if (Result == VK_ERROR_DEVICE_LOST) Device.MarkDeviceLost();
    return Result == VK_SUCCESS;
}

IRHIQueue* FVulkanDevice::GetQueue(EQueueType Type) {
    if (Device == VK_NULL_HANDLE) return nullptr;
    switch (Type) {
        case EQueueType::Graphics: return &GraphicsSubmission;
        case EQueueType::Transfer: return &TransferSubmission;
        case EQueueType::Compute: return Capabilities.bSupportsComputeQueue ? &ComputeSubmission : nullptr;
    }
    return nullptr;
}

bool FVulkanDevice::Initialize(const FVulkanRHICreateInfo& CreateInfo) {
    Shutdown();
    AutoPipelineCachePath = CreateInfo.PipelineCachePath;

    if (!Vk.LoadLibrary()) {
        LOG(LogRHI, Warning, "Vulkan library (libvulkan.so) not available");
        return false;
    }
    uint32 InstanceVersion = VK_API_VERSION_1_0;
    if (Vk.EnumerateInstanceVersion != nullptr) {
        Vk.EnumerateInstanceVersion(&InstanceVersion);
    }
    if (InstanceVersion < VK_API_VERSION_1_1) {
        LOG(LogRHI, Warning, "Vulkan 1.1+ required, instance version is 0x%x", InstanceVersion);
        Shutdown();
        return false;
    }

    if (!CreateInstance(CreateInfo) || !SelectPhysicalDevice(CreateInfo.bRequireSurfaceSupport) ||
        !CreateLogicalDevice() || !CreatePoolsAndCache(CreateInfo.PipelineCachePath)) {
        Shutdown();
        return false;
    }

    LOG(LogRHI, Display,
        "Vulkan 1.1 RHI ready: %s | validation=%d | ASTC=%d | timestamps=%d",
        *Capabilities.DeviceName, Capabilities.bValidationEnabled ? 1 : 0,
        Capabilities.bSupportsASTC_LDR ? 1 : 0, Capabilities.bSupportsTimestamps ? 1 : 0);
    return true;
}

void FVulkanDevice::Shutdown() {
    if (Device != VK_NULL_HANDLE) {
        WaitIdle();
        if (!AutoPipelineCachePath.IsEmpty() && PipelineCache != VK_NULL_HANDLE) {
            SavePipelineCache(AutoPipelineCachePath);
        }

        {
            std::lock_guard Lock(CacheMutex);
            for (int32 I = 0; I < FramebufferCache.Num(); ++I) {
                if (FramebufferCache[I].Handle != VK_NULL_HANDLE) {
                    Vk.DestroyFramebuffer(Device, FramebufferCache[I].Handle, nullptr);
                }
            }
            FramebufferCache.Empty();
            for (int32 I = 0; I < RenderPassCache.Num(); ++I) {
                if (RenderPassCache[I].Handle != VK_NULL_HANDLE) {
                    Vk.DestroyRenderPass(Device, RenderPassCache[I].Handle, nullptr);
                }
            }
            RenderPassCache.Empty();
        }

        if (TimestampQueryPool != VK_NULL_HANDLE) {
            Vk.DestroyQueryPool(Device, TimestampQueryPool, nullptr);
            TimestampQueryPool = VK_NULL_HANDLE;
        }
        if (PipelineCache != VK_NULL_HANDLE) {
            Vk.DestroyPipelineCache(Device, PipelineCache, nullptr);
            PipelineCache = VK_NULL_HANDLE;
        }
        if (DescriptorPool != VK_NULL_HANDLE) {
            Vk.DestroyDescriptorPool(Device, DescriptorPool, nullptr);
            DescriptorPool = VK_NULL_HANDLE;
        }
        if (CommandPool != VK_NULL_HANDLE) {
            Vk.DestroyCommandPool(Device, CommandPool, nullptr);
            CommandPool = VK_NULL_HANDLE;
        }
        if (Allocator != VK_NULL_HANDLE) {
            DestroyVulkanMemoryAllocator(Allocator);
            Allocator = VK_NULL_HANDLE;
        }
        Vk.DestroyDevice(Device, nullptr);
        Device = VK_NULL_HANDLE;
    }

    if (DebugMessenger != VK_NULL_HANDLE && Vk.DestroyDebugUtilsMessengerEXT != nullptr &&
        Instance != VK_NULL_HANDLE) {
        Vk.DestroyDebugUtilsMessengerEXT(Instance, DebugMessenger, nullptr);
        DebugMessenger = VK_NULL_HANDLE;
    }
    if (Instance != VK_NULL_HANDLE && Vk.DestroyInstance != nullptr) {
        Vk.DestroyInstance(Instance, nullptr);
        Instance = VK_NULL_HANDLE;
    }
    GraphicsQueue = VK_NULL_HANDLE;
    GraphicsQueueFamily = UINT32_MAX;
    PhysicalDevice = VK_NULL_HANDLE;
    Vk.Unload();
}

bool FVulkanDevice::CreateInstance(const FVulkanRHICreateInfo& CreateInfo) {
    uint32 ExtCount = 0;
    Vk.EnumerateInstanceExtensionProperties(nullptr, &ExtCount, nullptr);
    TArray<VkExtensionProperties> AvailableExts;
    AvailableExts.SetNum(static_cast<int32>(ExtCount));
    if (ExtCount > 0) {
        Vk.EnumerateInstanceExtensionProperties(nullptr, &ExtCount, AvailableExts.GetData());
    }

    TArray<const char*> EnabledExts;
    if (HasExtension(AvailableExts, VK_KHR_SURFACE_EXTENSION_NAME)) {
        EnabledExts.Add(VK_KHR_SURFACE_EXTENSION_NAME);
#if defined(__ANDROID__)
        if (HasExtension(AvailableExts, VK_KHR_ANDROID_SURFACE_EXTENSION_NAME)) {
            EnabledExts.Add(VK_KHR_ANDROID_SURFACE_EXTENSION_NAME);
        } else if (CreateInfo.bRequireSurfaceSupport) {
            LOG(LogRHI, Error, "VK_KHR_android_surface extension missing");
            return false;
        }
#elif defined(LSG_VULKAN_XCB)
        if (HasExtension(AvailableExts, VK_KHR_XCB_SURFACE_EXTENSION_NAME)) {
            EnabledExts.Add(VK_KHR_XCB_SURFACE_EXTENSION_NAME);
        } else if (CreateInfo.bRequireSurfaceSupport) {
            LOG(LogRHI, Error, "VK_KHR_xcb_surface extension missing");
            return false;
        }
#endif
    } else if (CreateInfo.bRequireSurfaceSupport) {
        LOG(LogRHI, Error, "VK_KHR_surface extension missing");
        return false;
    }

    TArray<const char*> EnabledLayers;
    TArray<VkExtensionProperties> LayerExtensions;
    Capabilities.bValidationEnabled = false;
    bHasDebugUtils = false;

    if (CreateInfo.bEnableValidation) {
        uint32 LayerCount = 0;
        Vk.EnumerateInstanceLayerProperties(&LayerCount, nullptr);
        TArray<VkLayerProperties> AvailableLayers;
        AvailableLayers.SetNum(static_cast<int32>(LayerCount));
        if (LayerCount > 0) {
            Vk.EnumerateInstanceLayerProperties(&LayerCount, AvailableLayers.GetData());
        }
        if (HasLayer(AvailableLayers, "VK_LAYER_KHRONOS_validation")) {
            EnabledLayers.Add("VK_LAYER_KHRONOS_validation");
            Capabilities.bValidationEnabled = true;
            uint32 LayerExtCount = 0;
            Vk.EnumerateInstanceExtensionProperties("VK_LAYER_KHRONOS_validation", &LayerExtCount, nullptr);
            LayerExtensions.SetNum(static_cast<int32>(LayerExtCount));
            if (LayerExtCount > 0)
                Vk.EnumerateInstanceExtensionProperties("VK_LAYER_KHRONOS_validation", &LayerExtCount,
                                                        LayerExtensions.GetData());
        } else {
            LOG(LogRHI, Error, "Debug Vulkan requires VK_LAYER_KHRONOS_validation");
            return false;
        }
    }

    if (HasExtension(AvailableExts, VK_EXT_DEBUG_UTILS_EXTENSION_NAME) ||
        HasExtension(LayerExtensions, VK_EXT_DEBUG_UTILS_EXTENSION_NAME)) {
        EnabledExts.Add(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
        bHasDebugUtils = true;
    }
    if (CreateInfo.bEnableValidation && !bHasDebugUtils) {
        LOG(LogRHI, Error, "Debug Vulkan requires VK_EXT_debug_utils for validation reporting");
        return false;
    }
    const bool bSyncValidation = Capabilities.bValidationEnabled &&
        (HasExtension(LayerExtensions, VK_EXT_VALIDATION_FEATURES_EXTENSION_NAME) ||
         HasExtension(AvailableExts, VK_EXT_VALIDATION_FEATURES_EXTENSION_NAME));
    if (bSyncValidation) EnabledExts.Add(VK_EXT_VALIDATION_FEATURES_EXTENSION_NAME);

    VkApplicationInfo AppInfo{};
    AppInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    AppInfo.pApplicationName =
        CreateInfo.AppName.IsEmpty() ? "LSG ENGINE" : *CreateInfo.AppName;
    AppInfo.applicationVersion = VK_MAKE_VERSION(0, 1, 5);
    AppInfo.pEngineName = "LSG ENGINE";
    AppInfo.engineVersion = VK_MAKE_VERSION(0, 1, 5);
    AppInfo.apiVersion = VK_API_VERSION_1_1;

    VkDebugUtilsMessengerCreateInfoEXT DebugCreateInfo{};
    DebugCreateInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
    DebugCreateInfo.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
                                      VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
    DebugCreateInfo.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
                                  VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                                  VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
    DebugCreateInfo.pfnUserCallback = VulkanDebugCallback;
    DebugCreateInfo.pUserData = this;
    const VkValidationFeatureEnableEXT SyncFeature =
        VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT;
    VkValidationFeaturesEXT ValidationFeatures{};
    ValidationFeatures.sType = VK_STRUCTURE_TYPE_VALIDATION_FEATURES_EXT;
    ValidationFeatures.enabledValidationFeatureCount = 1;
    ValidationFeatures.pEnabledValidationFeatures = &SyncFeature;
    if (bSyncValidation) DebugCreateInfo.pNext = &ValidationFeatures;

    VkInstanceCreateInfo InstInfo{};
    InstInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    InstInfo.pApplicationInfo = &AppInfo;
    InstInfo.enabledLayerCount = static_cast<uint32>(EnabledLayers.Num());
    InstInfo.ppEnabledLayerNames = EnabledLayers.GetData();
    InstInfo.enabledExtensionCount = static_cast<uint32>(EnabledExts.Num());
    InstInfo.ppEnabledExtensionNames = EnabledExts.GetData();
    if (bHasDebugUtils && Capabilities.bValidationEnabled) {
        InstInfo.pNext = &DebugCreateInfo;
    }

    const VkResult Res = Vk.CreateInstance(&InstInfo, nullptr, &Instance);
    if (Res != VK_SUCCESS || !Vk.LoadInstance(Instance)) {
        LOG(LogRHI, Error, "vkCreateInstance failed: %d", static_cast<int>(Res));
        return false;
    }

    if (bHasDebugUtils && Capabilities.bValidationEnabled &&
        Vk.CreateDebugUtilsMessengerEXT != nullptr) {
        DebugCreateInfo.pNext = nullptr;
        if (Vk.CreateDebugUtilsMessengerEXT(Instance, &DebugCreateInfo, nullptr, &DebugMessenger) != VK_SUCCESS)
            return false;
    } else if (Capabilities.bValidationEnabled) {
        return false;
    }
    return true;
}

bool FVulkanDevice::SelectPhysicalDevice(bool bRequireSurfaceSupport) {
    uint32 Count = 0;
    Vk.EnumeratePhysicalDevices(Instance, &Count, nullptr);
    if (Count == 0) {
        LOG(LogRHI, Error, "No Vulkan physical devices available");
        return false;
    }
    TArray<VkPhysicalDevice> Devices;
    Devices.SetNum(static_cast<int32>(Count));
    Vk.EnumeratePhysicalDevices(Instance, &Count, Devices.GetData());

    int32 BestScore = -1;
    VkPhysicalDevice BestDevice = VK_NULL_HANDLE;
    uint32 BestQueueFamily = UINT32_MAX;
    VkPhysicalDeviceProperties BestProps{};
    VkQueueFamilyProperties BestQueueProps{};

    for (uint32 I = 0; I < Count; ++I) {
        VkPhysicalDevice Candidate = Devices[static_cast<int32>(I)];
        VkPhysicalDeviceProperties Props{};
        Vk.GetPhysicalDeviceProperties(Candidate, &Props);
        if (Props.apiVersion < VK_API_VERSION_1_1) {
            continue;
        }
        if (bRequireSurfaceSupport) {
            uint32 ExtensionCount = 0;
            Vk.EnumerateDeviceExtensionProperties(Candidate, nullptr, &ExtensionCount, nullptr);
            TArray<VkExtensionProperties> Extensions;
            Extensions.SetNum(static_cast<int32>(ExtensionCount));
            Vk.EnumerateDeviceExtensionProperties(Candidate, nullptr, &ExtensionCount,
                                                   Extensions.GetData());
            if (!HasExtension(Extensions, VK_KHR_SWAPCHAIN_EXTENSION_NAME)) continue;
        }
        uint32 QCount = 0;
        Vk.GetPhysicalDeviceQueueFamilyProperties(Candidate, &QCount, nullptr);
        TArray<VkQueueFamilyProperties> QProps;
        QProps.SetNum(static_cast<int32>(QCount));
        Vk.GetPhysicalDeviceQueueFamilyProperties(Candidate, &QCount, QProps.GetData());

        uint32 ChosenQ = UINT32_MAX;
        for (uint32 Q = 0; Q < QCount; ++Q) {
            if ((QProps[static_cast<int32>(Q)].queueFlags & VK_QUEUE_GRAPHICS_BIT) != 0) {
                ChosenQ = Q;
                break;
            }
        }
        if (ChosenQ == UINT32_MAX) {
            continue;
        }
        const int32 Score = ScoreDeviceType(Props.deviceType);
        if (Score > BestScore) {
            BestScore = Score;
            BestDevice = Candidate;
            BestQueueFamily = ChosenQ;
            BestProps = Props;
            BestQueueProps = QProps[static_cast<int32>(ChosenQ)];
        }
    }

    if (BestDevice == VK_NULL_HANDLE) {
        LOG(LogRHI, Error, "No Vulkan 1.1 physical device with graphics queue found");
        return false;
    }

    PhysicalDevice = BestDevice;
    GraphicsQueueFamily = BestQueueFamily;
    PhysicalProps = BestProps;

    VkPhysicalDeviceFeatures Features{};
    Vk.GetPhysicalDeviceFeatures(PhysicalDevice, &Features);
    VkFormatProperties AstcProps{};
    Vk.GetPhysicalDeviceFormatProperties(PhysicalDevice, VK_FORMAT_ASTC_4x4_SRGB_BLOCK,
                                         &AstcProps);

    Capabilities.DeviceName = BestProps.deviceName;
    Capabilities.ApiVersion = BestProps.apiVersion;
    Capabilities.VendorId = BestProps.vendorID;
    Capabilities.DeviceId = BestProps.deviceID;
    Capabilities.bSupportsASTC_LDR =
        (Features.textureCompressionASTC_LDR == VK_TRUE) &&
        ((AstcProps.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT) != 0);
    Capabilities.bSupportsTimestamps = (BestProps.limits.timestampComputeAndGraphics == VK_TRUE) &&
                                       (BestQueueProps.timestampValidBits > 0);
    Capabilities.TimestampPeriodNs = BestProps.limits.timestampPeriod;
    Capabilities.TimestampValidBits = BestQueueProps.timestampValidBits;
    Capabilities.bSupportsPreRotation = true;
    Capabilities.bSupportsComputeQueue = (BestQueueProps.queueFlags & VK_QUEUE_COMPUTE_BIT) != 0;
    Capabilities.MaxTextureDimension2D = BestProps.limits.maxImageDimension2D;
    Capabilities.MaxPushConstantsSize = BestProps.limits.maxPushConstantsSize;
    Capabilities.PreferredDepthFormat = EPixelFormat::Unknown;
    for (const EPixelFormat Format : {EPixelFormat::D32_SFLOAT, EPixelFormat::D24_UNORM_S8_UINT,
                                      EPixelFormat::D16_UNORM}) {
        VkFormatProperties FormatProps{};
        Vk.GetPhysicalDeviceFormatProperties(PhysicalDevice, ToVkFormat(Format), &FormatProps);
        if ((FormatProps.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) != 0) {
            Capabilities.PreferredDepthFormat = Format;
            break;
        }
    }
    if (Capabilities.PreferredDepthFormat == EPixelFormat::Unknown) return false;
    return true;
}

bool FVulkanDevice::CreateLogicalDevice() {
    uint32 ExtCount = 0;
    Vk.EnumerateDeviceExtensionProperties(PhysicalDevice, nullptr, &ExtCount, nullptr);
    TArray<VkExtensionProperties> DeviceExts;
    DeviceExts.SetNum(static_cast<int32>(ExtCount));
    if (ExtCount > 0) {
        Vk.EnumerateDeviceExtensionProperties(PhysicalDevice, nullptr, &ExtCount,
                                              DeviceExts.GetData());
    }

    TArray<const char*> EnabledExts;
    if (HasExtension(DeviceExts, VK_KHR_SWAPCHAIN_EXTENSION_NAME)) {
        EnabledExts.Add(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
    }

    VkPhysicalDeviceFeatures EnabledFeatures{};
    if (Capabilities.bSupportsASTC_LDR) {
        EnabledFeatures.textureCompressionASTC_LDR = VK_TRUE;
    }

    const float Priority = 1.0f;
    VkDeviceQueueCreateInfo QueueInfo{};
    QueueInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    QueueInfo.queueFamilyIndex = GraphicsQueueFamily;
    QueueInfo.queueCount = 1;
    QueueInfo.pQueuePriorities = &Priority;

    VkDeviceCreateInfo DevInfo{};
    DevInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    DevInfo.queueCreateInfoCount = 1;
    DevInfo.pQueueCreateInfos = &QueueInfo;
    DevInfo.enabledExtensionCount = static_cast<uint32>(EnabledExts.Num());
    DevInfo.ppEnabledExtensionNames = EnabledExts.GetData();
    DevInfo.pEnabledFeatures = &EnabledFeatures;

    const VkResult Res = Vk.CreateDevice(PhysicalDevice, &DevInfo, nullptr, &Device);
    if (Res != VK_SUCCESS || !Vk.LoadDevice(Device)) {
        LOG(LogRHI, Error, "vkCreateDevice failed: %d", static_cast<int>(Res));
        return false;
    }

    Vk.GetDeviceQueue(Device, GraphicsQueueFamily, 0, &GraphicsQueue);
    Allocator = CreateVulkanMemoryAllocator(Instance, PhysicalDevice, Device, Vk);
    if (Allocator == VK_NULL_HANDLE) {
        LOG(LogRHI, Error, "VMA allocator creation failed");
        return false;
    }
    return true;
}

bool FVulkanDevice::CreatePoolsAndCache(const LString& PipelineCachePath) {
    VkCommandPoolCreateInfo CmdPoolInfo{};
    CmdPoolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    CmdPoolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    CmdPoolInfo.queueFamilyIndex = GraphicsQueueFamily;
    if (Vk.CreateCommandPool(Device, &CmdPoolInfo, nullptr, &CommandPool) != VK_SUCCESS) {
        return false;
    }

    VkDescriptorPoolSize PoolSizes[3]{};
    PoolSizes[0] = {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 256};
    PoolSizes[1] = {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 256};
    PoolSizes[2] = {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 128};

    VkDescriptorPoolCreateInfo DescPoolInfo{};
    DescPoolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    DescPoolInfo.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
    DescPoolInfo.maxSets = 256;
    DescPoolInfo.poolSizeCount = 3;
    DescPoolInfo.pPoolSizes = PoolSizes;
    if (Vk.CreateDescriptorPool(Device, &DescPoolInfo, nullptr, &DescriptorPool) != VK_SUCCESS) {
        return false;
    }

    if (Capabilities.bSupportsTimestamps) {
        VkQueryPoolCreateInfo QueryInfo{};
        QueryInfo.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
        QueryInfo.queryType = VK_QUERY_TYPE_TIMESTAMP;
        QueryInfo.queryCount = MaxTimestampQueries;
        if (Vk.CreateQueryPool(Device, &QueryInfo, nullptr, &TimestampQueryPool) != VK_SUCCESS) {
            Capabilities.bSupportsTimestamps = false;
            TimestampQueryPool = VK_NULL_HANDLE;
        }
    }

    if (!PipelineCachePath.IsEmpty() && FPlatformFile::FileExists(PipelineCachePath)) {
        if (LoadPipelineCache(PipelineCachePath)) {
            return true;
        }
    } else {
        LOG(LogRHI, Display, "Pipeline cache: none");
    }

    VkPipelineCacheCreateInfo CacheInfo{};
    CacheInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO;
    return Vk.CreatePipelineCache(Device, &CacheInfo, nullptr, &PipelineCache) == VK_SUCCESS;
}

TUniquePtr<IRHIBuffer> FVulkanDevice::CreateBuffer(const FBufferDesc& Desc) {
    if (Device == VK_NULL_HANDLE || Allocator == VK_NULL_HANDLE || Desc.Size == 0) {
        return nullptr;
    }

    VkBufferCreateInfo BufInfo{};
    BufInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    BufInfo.size = Desc.Size;
    BufInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    if (HasFlag(Desc.Usage, EBufferUsage::Vertex)) {
        BufInfo.usage |= VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
    }
    if (HasFlag(Desc.Usage, EBufferUsage::Index)) {
        BufInfo.usage |= VK_BUFFER_USAGE_INDEX_BUFFER_BIT;
    }
    if (HasFlag(Desc.Usage, EBufferUsage::Uniform)) {
        BufInfo.usage |= VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT;
    }
    if (HasFlag(Desc.Usage, EBufferUsage::Storage)) {
        BufInfo.usage |= VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
    }
    if (HasFlag(Desc.Usage, EBufferUsage::TransferSrc)) {
        BufInfo.usage |= VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
    }
    if (HasFlag(Desc.Usage, EBufferUsage::TransferDst)) {
        BufInfo.usage |= VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    }
    if (BufInfo.usage == 0) {
        BufInfo.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    }

    VmaAllocationCreateInfo AllocInfo{};
    AllocInfo.usage = VMA_MEMORY_USAGE_AUTO;
    if (Desc.bHostVisible) {
        const bool bReadbackOnly = HasFlag(Desc.Usage, EBufferUsage::TransferDst) &&
                                   !HasFlag(Desc.Usage, EBufferUsage::TransferSrc) &&
                                   !HasFlag(Desc.Usage, EBufferUsage::Uniform);
        AllocInfo.flags = VMA_ALLOCATION_CREATE_MAPPED_BIT |
                          (bReadbackOnly ? VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT
                                         : VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT);
    }

    VkBuffer Handle = VK_NULL_HANDLE;
    VmaAllocation Allocation = VK_NULL_HANDLE;
    VmaAllocationInfo OutInfo{};
    if (vmaCreateBuffer(Allocator, &BufInfo, &AllocInfo, &Handle, &Allocation, &OutInfo) !=
        VK_SUCCESS) {
        return nullptr;
    }
    SetObjectDebugName(VK_OBJECT_TYPE_BUFFER, reinterpret_cast<uint64>(Handle),
                       Desc.DebugName.IsEmpty() ? nullptr : *Desc.DebugName);
    return MakeUnique<FVulkanBuffer>(*this, Desc, Handle, Allocation, OutInfo.pMappedData);
}

TUniquePtr<IRHITexture> FVulkanDevice::CreateTexture(const FTextureDesc& Desc) {
    if (Device == VK_NULL_HANDLE || Allocator == VK_NULL_HANDLE || Desc.Width == 0 ||
        Desc.Height == 0 || Desc.MipLevels == 0 || Desc.MipLevels > 32 ||
        Desc.Width > Capabilities.MaxTextureDimension2D || Desc.Height > Capabilities.MaxTextureDimension2D) {
        return nullptr;
    }
    const VkFormat VkFmt = ToVkFormat(Desc.Format);
    if (VkFmt == VK_FORMAT_UNDEFINED) {
        return nullptr;
    }
    if (IsASTCFormat(Desc.Format) && !Capabilities.bSupportsASTC_LDR) {
        LOG(LogRHI, Warning, "ASTC format requested on device without ASTC LDR support");
        return nullptr;
    }

    VkImageCreateInfo ImgInfo{};
    ImgInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    ImgInfo.imageType = VK_IMAGE_TYPE_2D;
    ImgInfo.format = VkFmt;
    ImgInfo.extent = {Desc.Width, Desc.Height, 1};
    ImgInfo.mipLevels = Desc.MipLevels > 0 ? Desc.MipLevels : 1;
    ImgInfo.arrayLayers = 1;
    ImgInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    ImgInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    ImgInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    ImgInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

    if (HasFlag(Desc.Usage, ETextureUsage::Sampled)) {
        ImgInfo.usage |= VK_IMAGE_USAGE_SAMPLED_BIT;
    }
    if (HasFlag(Desc.Usage, ETextureUsage::ColorAttachment)) {
        ImgInfo.usage |= VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    }
    if (HasFlag(Desc.Usage, ETextureUsage::DepthStencilAttachment)) {
        ImgInfo.usage |= VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    }
    if (HasFlag(Desc.Usage, ETextureUsage::Storage)) {
        ImgInfo.usage |= VK_IMAGE_USAGE_STORAGE_BIT;
    }
    if (HasFlag(Desc.Usage, ETextureUsage::TransferSrc)) {
        ImgInfo.usage |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    }
    if (HasFlag(Desc.Usage, ETextureUsage::TransferDst)) {
        ImgInfo.usage |= VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    }

    VmaAllocationCreateInfo AllocInfo{};
    AllocInfo.usage = VMA_MEMORY_USAGE_AUTO;

    VkImage Image = VK_NULL_HANDLE;
    VmaAllocation Allocation = VK_NULL_HANDLE;
    if (vmaCreateImage(Allocator, &ImgInfo, &AllocInfo, &Image, &Allocation, nullptr) !=
        VK_SUCCESS) {
        return nullptr;
    }

    VkImageViewCreateInfo ViewInfo{};
    ViewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    ViewInfo.image = Image;
    ViewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    ViewInfo.format = VkFmt;
    ViewInfo.subresourceRange.aspectMask =
        IsDepthFormat(Desc.Format) ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT;
    ViewInfo.subresourceRange.baseMipLevel = 0;
    ViewInfo.subresourceRange.levelCount = ImgInfo.mipLevels;
    ViewInfo.subresourceRange.baseArrayLayer = 0;
    ViewInfo.subresourceRange.layerCount = 1;

    VkImageView View = VK_NULL_HANDLE;
    if (Vk.CreateImageView(Device, &ViewInfo, nullptr, &View) != VK_SUCCESS) {
        vmaDestroyImage(Allocator, Image, Allocation);
        return nullptr;
    }
    SetObjectDebugName(VK_OBJECT_TYPE_IMAGE, reinterpret_cast<uint64>(Image),
                       Desc.DebugName.IsEmpty() ? nullptr : *Desc.DebugName);
    return MakeUnique<FVulkanTexture>(*this, Desc, Image, Allocation, View);
}

TUniquePtr<IRHISampler> FVulkanDevice::CreateSampler(const FSamplerDesc& Desc) {
    if (Device == VK_NULL_HANDLE) {
        return nullptr;
    }
    VkSamplerCreateInfo Info{};
    Info.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    Info.minFilter = ToVkFilter(Desc.MinFilter);
    Info.magFilter = ToVkFilter(Desc.MagFilter);
    Info.mipmapMode = ToVkMipFilter(Desc.MipFilter);
    Info.addressModeU = ToVkAddressMode(Desc.AddressU);
    Info.addressModeV = ToVkAddressMode(Desc.AddressV);
    Info.addressModeW = ToVkAddressMode(Desc.AddressW);
    Info.maxLod = VK_LOD_CLAMP_NONE;

    VkSampler Sampler = VK_NULL_HANDLE;
    if (Vk.CreateSampler(Device, &Info, nullptr, &Sampler) != VK_SUCCESS) {
        return nullptr;
    }
    SetObjectDebugName(VK_OBJECT_TYPE_SAMPLER, reinterpret_cast<uint64>(Sampler),
                       Desc.DebugName.IsEmpty() ? nullptr : *Desc.DebugName);
    return MakeUnique<FVulkanSampler>(*this, Sampler);
}

TUniquePtr<IRHIShader> FVulkanDevice::CreateShader(const FShaderDesc& Desc) {
    if (Device == VK_NULL_HANDLE || Desc.SpirvWords == nullptr || Desc.WordCount == 0) {
        return nullptr;
    }
    VkShaderModuleCreateInfo Info{};
    Info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    Info.codeSize = static_cast<size_t>(Desc.WordCount) * sizeof(uint32);
    Info.pCode = Desc.SpirvWords;

    VkShaderModule Module = VK_NULL_HANDLE;
    if (Vk.CreateShaderModule(Device, &Info, nullptr, &Module) != VK_SUCCESS) {
        return nullptr;
    }
    SetObjectDebugName(VK_OBJECT_TYPE_SHADER_MODULE, reinterpret_cast<uint64>(Module),
                       Desc.DebugName.IsEmpty() ? nullptr : *Desc.DebugName);
    return MakeUnique<FVulkanShader>(*this, Desc.Stage, Module,
                                     Desc.EntryPoint != nullptr ? Desc.EntryPoint : "main");
}

TUniquePtr<IRHIDescriptorSetLayout> FVulkanDevice::CreateDescriptorSetLayout(
    const FRHIDescriptorSetLayoutDesc& Desc) {
    if (Device == VK_NULL_HANDLE) {
        return nullptr;
    }
    TArray<VkDescriptorSetLayoutBinding> Bindings;
    Bindings.Reserve(Desc.Bindings.Num());
    for (int32 I = 0; I < Desc.Bindings.Num(); ++I) {
        const FRHIDescriptorBinding& B = Desc.Bindings[I];
        VkDescriptorSetLayoutBinding VkB{};
        VkB.binding = B.Binding;
        VkB.descriptorType = ToVkDescriptorType(B.Type);
        VkB.descriptorCount = B.Count;
        VkB.stageFlags = ToVkStageFlags(B.Stages);
        Bindings.Add(VkB);
    }

    VkDescriptorSetLayoutCreateInfo Info{};
    Info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    Info.bindingCount = static_cast<uint32>(Bindings.Num());
    Info.pBindings = Bindings.GetData();

    VkDescriptorSetLayout Layout = VK_NULL_HANDLE;
    if (Vk.CreateDescriptorSetLayout(Device, &Info, nullptr, &Layout) != VK_SUCCESS) {
        return nullptr;
    }
    return MakeUnique<FVulkanDescriptorSetLayout>(*this, Layout);
}

TUniquePtr<IRHIDescriptorSet> FVulkanDevice::CreateDescriptorSet(IRHIDescriptorSetLayout* Layout) {
    if (Device == VK_NULL_HANDLE || DescriptorPool == VK_NULL_HANDLE || Layout == nullptr) {
        return nullptr;
    }
    auto* VkLayout = static_cast<FVulkanDescriptorSetLayout*>(Layout);
    VkDescriptorSetLayout LayoutHandle = VkLayout->GetHandle();

    VkDescriptorSetAllocateInfo Info{};
    Info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    Info.descriptorPool = DescriptorPool;
    Info.descriptorSetCount = 1;
    Info.pSetLayouts = &LayoutHandle;

    VkDescriptorSet Set = VK_NULL_HANDLE;
    if (Vk.AllocateDescriptorSets(Device, &Info, &Set) != VK_SUCCESS) {
        return nullptr;
    }
    return MakeUnique<FVulkanDescriptorSet>(*this, Set);
}

void FVulkanDevice::UpdateDescriptorSet(IRHIDescriptorSet* Set, const FRHIDescriptorWrite* Writes,
                                        uint32 Count) {
    if (Device == VK_NULL_HANDLE || Set == nullptr || Writes == nullptr || Count == 0) {
        return;
    }
    auto* VkSet = static_cast<FVulkanDescriptorSet*>(Set);
    TArray<VkDescriptorBufferInfo> BufInfos;
    TArray<VkDescriptorImageInfo> ImgInfos;
    TArray<VkWriteDescriptorSet> VkWrites;
    BufInfos.SetNum(static_cast<int32>(Count));
    ImgInfos.SetNum(static_cast<int32>(Count));
    VkWrites.Reserve(static_cast<int32>(Count));

    for (uint32 I = 0; I < Count; ++I) {
        const FRHIDescriptorWrite& W = Writes[I];
        VkWriteDescriptorSet Write{};
        Write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        Write.dstSet = VkSet->GetHandle();
        Write.dstBinding = W.Binding;
        Write.descriptorCount = 1;
        Write.descriptorType = ToVkDescriptorType(W.Type);

        if (W.Type == EDescriptorType::CombinedImageSampler) {
            auto* VkTex = static_cast<FVulkanTexture*>(W.Texture);
            auto* VkSamp = static_cast<FVulkanSampler*>(W.Sampler);
            if (VkTex == nullptr || VkSamp == nullptr) {
                continue;
            }
            ImgInfos[static_cast<int32>(I)] = {VkSamp->GetHandle(), VkTex->GetView(),
                IsDepthFormat(VkTex->GetFormat()) ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL
                                                : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            Write.pImageInfo = &ImgInfos[static_cast<int32>(I)];
        } else {
            auto* VkBuf = static_cast<FVulkanBuffer*>(W.Buffer);
            if (VkBuf == nullptr) {
                continue;
            }
            const uint64 Range = W.BufferRange == 0 ? VK_WHOLE_SIZE : W.BufferRange;
            BufInfos[static_cast<int32>(I)] = {VkBuf->GetHandle(), W.BufferOffset, Range};
            Write.pBufferInfo = &BufInfos[static_cast<int32>(I)];
        }
        VkWrites.Add(Write);
    }

    if (VkWrites.Num() > 0) {
        Vk.UpdateDescriptorSets(Device, static_cast<uint32>(VkWrites.Num()), VkWrites.GetData(), 0,
                                nullptr);
    }
}

TUniquePtr<IRHIPipelineLayout> FVulkanDevice::CreatePipelineLayout(
    const FRHIPipelineLayoutDesc& Desc) {
    if (Device == VK_NULL_HANDLE) {
        return nullptr;
    }
    TArray<VkDescriptorSetLayout> SetLayouts;
    SetLayouts.Reserve(Desc.SetLayouts.Num());
    for (int32 I = 0; I < Desc.SetLayouts.Num(); ++I) {
        auto* VkSetLayout = static_cast<FVulkanDescriptorSetLayout*>(Desc.SetLayouts[I]);
        if (VkSetLayout != nullptr) {
            SetLayouts.Add(VkSetLayout->GetHandle());
        }
    }

    TArray<VkPushConstantRange> Ranges;
    Ranges.Reserve(Desc.PushConstants.Num());
    for (int32 I = 0; I < Desc.PushConstants.Num(); ++I) {
        VkPushConstantRange Range{};
        Range.stageFlags = ToVkStageFlags(Desc.PushConstants[I].Stages);
        Range.offset = Desc.PushConstants[I].Offset;
        Range.size = Desc.PushConstants[I].Size;
        Ranges.Add(Range);
    }

    VkPipelineLayoutCreateInfo Info{};
    Info.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    Info.setLayoutCount = static_cast<uint32>(SetLayouts.Num());
    Info.pSetLayouts = SetLayouts.GetData();
    Info.pushConstantRangeCount = static_cast<uint32>(Ranges.Num());
    Info.pPushConstantRanges = Ranges.GetData();

    VkPipelineLayout Layout = VK_NULL_HANDLE;
    if (Vk.CreatePipelineLayout(Device, &Info, nullptr, &Layout) != VK_SUCCESS) {
        return nullptr;
    }
    return MakeUnique<FVulkanPipelineLayout>(*this, Layout);
}

TUniquePtr<IRHIPipeline> FVulkanDevice::CreateGraphicsPipeline(const FPipelineDesc& Desc) {
    if (Device == VK_NULL_HANDLE || Desc.VertexShader == nullptr ||
        Desc.FragmentShader == nullptr || Desc.Layout == nullptr) {
        return nullptr;
    }
    auto* VkVert = static_cast<FVulkanShader*>(Desc.VertexShader);
    auto* VkFrag = static_cast<FVulkanShader*>(Desc.FragmentShader);
    auto* VkLayout = static_cast<FVulkanPipelineLayout*>(Desc.Layout);

    FVulkanRenderPassKey RPKey;
    for (int32 I = 0; I < Desc.ColorFormats.Num(); ++I) {
        RPKey.ColorFormats.Add(Desc.ColorFormats[I]);
        RPKey.ColorLoadOps.Add(ELoadOp::Clear);
        RPKey.ColorStoreOps.Add(EStoreOp::Store);
    }
    RPKey.DepthFormat = Desc.DepthFormat;
    if (Desc.DepthFormat != EPixelFormat::Unknown) {
        RPKey.DepthLoadOp = ELoadOp::Clear;
        RPKey.DepthStoreOp = EStoreOp::DontCare;
    }

    VkRenderPass CompatibleRP = GetOrCreateRenderPass(RPKey);
    if (CompatibleRP == VK_NULL_HANDLE) {
        return nullptr;
    }

    VkPipelineShaderStageCreateInfo Stages[2]{};
    Stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    Stages[0].stage = ToVkShaderStage(VkVert->GetStage());
    Stages[0].module = VkVert->GetModule();
    Stages[0].pName = VkVert->GetEntryPoint();

    Stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    Stages[1].stage = ToVkShaderStage(VkFrag->GetStage());
    Stages[1].module = VkFrag->GetModule();
    Stages[1].pName = VkFrag->GetEntryPoint();

    VkVertexInputBindingDescription Binding{};
    Binding.binding = 0;
    Binding.stride = Desc.VertexLayout.Stride;
    Binding.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;

    TArray<VkVertexInputAttributeDescription> Attrs;
    Attrs.Reserve(Desc.VertexLayout.Attributes.Num());
    for (int32 I = 0; I < Desc.VertexLayout.Attributes.Num(); ++I) {
        const FVertexAttribute& A = Desc.VertexLayout.Attributes[I];
        VkVertexInputAttributeDescription VkA{};
        VkA.location = A.Location;
        VkA.binding = A.Binding;
        VkA.format = ToVkVertexFormat(A.Format);
        VkA.offset = A.Offset;
        Attrs.Add(VkA);
    }

    VkPipelineVertexInputStateCreateInfo VertexInput{};
    VertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    if (Desc.VertexLayout.Stride > 0) {
        VertexInput.vertexBindingDescriptionCount = 1;
        VertexInput.pVertexBindingDescriptions = &Binding;
        VertexInput.vertexAttributeDescriptionCount = static_cast<uint32>(Attrs.Num());
        VertexInput.pVertexAttributeDescriptions = Attrs.GetData();
    }

    VkPipelineInputAssemblyStateCreateInfo InputAssembly{};
    InputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    InputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

    VkPipelineViewportStateCreateInfo ViewportState{};
    ViewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    ViewportState.viewportCount = 1;
    ViewportState.scissorCount = 1;

    VkPipelineRasterizationStateCreateInfo Raster{};
    Raster.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    Raster.polygonMode = VK_POLYGON_MODE_FILL;
    Raster.cullMode = ToVkCullMode(Desc.CullMode);
    Raster.frontFace = Desc.FrontFace == EFrontFace::Clockwise ? VK_FRONT_FACE_CLOCKWISE
                                                               : VK_FRONT_FACE_COUNTER_CLOCKWISE;
    Raster.lineWidth = 1.0f;

    VkPipelineMultisampleStateCreateInfo Multisample{};
    Multisample.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    Multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineDepthStencilStateCreateInfo DepthStencil{};
    DepthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    DepthStencil.depthTestEnable = Desc.bDepthTest ? VK_TRUE : VK_FALSE;
    DepthStencil.depthWriteEnable = Desc.bDepthWrite ? VK_TRUE : VK_FALSE;
    DepthStencil.depthCompareOp = ToVkCompareOp(Desc.DepthCompare);
    DepthStencil.stencilTestEnable = Desc.bStencilTest ? VK_TRUE : VK_FALSE;
    DepthStencil.front.compareOp = ToVkCompareOp(Desc.StencilCompare);
    DepthStencil.front.failOp = DepthStencil.front.depthFailOp = VK_STENCIL_OP_KEEP;
    DepthStencil.front.passOp = Desc.bStencilReplace ? VK_STENCIL_OP_REPLACE : VK_STENCIL_OP_KEEP;
    DepthStencil.front.compareMask = 255;
    DepthStencil.front.writeMask = Desc.bStencilReplace ? 255 : 0;
    DepthStencil.front.reference = Desc.StencilReference;
    DepthStencil.back = DepthStencil.front;

    TArray<VkPipelineColorBlendAttachmentState> BlendAttachments;
    BlendAttachments.SetNum(Desc.ColorFormats.Num());
    for (int32 I = 0; I < BlendAttachments.Num(); ++I) {
        VkPipelineColorBlendAttachmentState& Att = BlendAttachments[I];
        Att.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                             VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
        if (!Desc.bColorWrite) Att.colorWriteMask = 0;
        if (Desc.BlendMode == EBlendMode::AlphaBlend) {
            Att.blendEnable = VK_TRUE;
            Att.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
            Att.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            Att.colorBlendOp = VK_BLEND_OP_ADD;
            Att.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            Att.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            Att.alphaBlendOp = VK_BLEND_OP_ADD;
        } else if (Desc.BlendMode == EBlendMode::Additive) {
            Att.blendEnable = VK_TRUE;
            Att.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
            Att.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
            Att.colorBlendOp = VK_BLEND_OP_ADD;
            Att.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            Att.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            Att.alphaBlendOp = VK_BLEND_OP_ADD;
        }
    }

    VkPipelineColorBlendStateCreateInfo ColorBlend{};
    ColorBlend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    ColorBlend.attachmentCount = static_cast<uint32>(BlendAttachments.Num());
    ColorBlend.pAttachments = BlendAttachments.GetData();

    const VkDynamicState DynamicStates[2] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo DynamicState{};
    DynamicState.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    DynamicState.dynamicStateCount = 2;
    DynamicState.pDynamicStates = DynamicStates;

    VkGraphicsPipelineCreateInfo PipeInfo{};
    PipeInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    PipeInfo.stageCount = 2;
    PipeInfo.pStages = Stages;
    PipeInfo.pVertexInputState = &VertexInput;
    PipeInfo.pInputAssemblyState = &InputAssembly;
    PipeInfo.pViewportState = &ViewportState;
    PipeInfo.pRasterizationState = &Raster;
    PipeInfo.pMultisampleState = &Multisample;
    PipeInfo.pDepthStencilState = &DepthStencil;
    PipeInfo.pColorBlendState = &ColorBlend;
    PipeInfo.pDynamicState = &DynamicState;
    PipeInfo.layout = VkLayout->GetHandle();
    PipeInfo.renderPass = CompatibleRP;
    PipeInfo.subpass = 0;

    VkPipeline Pipeline = VK_NULL_HANDLE;
    if (Vk.CreateGraphicsPipelines(Device, PipelineCache, 1, &PipeInfo, nullptr, &Pipeline) !=
        VK_SUCCESS) {
        return nullptr;
    }
    SetObjectDebugName(VK_OBJECT_TYPE_PIPELINE, reinterpret_cast<uint64>(Pipeline),
                       Desc.DebugName.IsEmpty() ? nullptr : *Desc.DebugName);
    return MakeUnique<FVulkanPipeline>(*this, Pipeline);
}

TUniquePtr<IRHIFence> FVulkanDevice::CreateFence(bool bSignaled) {
    if (Device == VK_NULL_HANDLE) {
        return nullptr;
    }
    VkFenceCreateInfo Info{};
    Info.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    if (bSignaled) {
        Info.flags = VK_FENCE_CREATE_SIGNALED_BIT;
    }
    VkFence Fence = VK_NULL_HANDLE;
    if (Vk.CreateFence(Device, &Info, nullptr, &Fence) != VK_SUCCESS) {
        return nullptr;
    }
    return MakeUnique<FVulkanFence>(*this, Fence);
}

TUniquePtr<IRHISwapchain> FVulkanDevice::CreateSwapchain(const FRHISwapchainDesc& Desc) {
    if (Device == VK_NULL_HANDLE) {
        return nullptr;
    }
    auto Swapchain = MakeUnique<FVulkanSwapchain>(*this, Desc);
    if (!Swapchain->Initialize()) {
        return nullptr;
    }
    return Swapchain;
}

TUniquePtr<IRHICommandList> FVulkanDevice::CreateCommandList(EQueueType Queue) {
    if (Device == VK_NULL_HANDLE || CommandPool == VK_NULL_HANDLE || GetQueue(Queue) == nullptr) {
        return nullptr;
    }
    VkCommandBufferAllocateInfo Info{};
    Info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    Info.commandPool = CommandPool;
    Info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    Info.commandBufferCount = 1;

    VkCommandBuffer Cmd = VK_NULL_HANDLE;
    if (Vk.AllocateCommandBuffers(Device, &Info, &Cmd) != VK_SUCCESS) {
        return nullptr;
    }
    return MakeUnique<FVulkanCommandList>(*this, Cmd, Queue);
}

bool FVulkanDevice::Submit(IRHICommandList* CommandList, IRHIFence* SignalFence) {
    if (Device == VK_NULL_HANDLE || CommandList == nullptr || bDeviceLost.load()) {
        return false;
    }
    auto* VkCmd = static_cast<FVulkanCommandList*>(CommandList);
    VkCommandBuffer CmdHandle = VkCmd->GetHandle();
    VkFence FenceHandle =
        SignalFence != nullptr ? static_cast<FVulkanFence*>(SignalFence)->GetHandle() : VK_NULL_HANDLE;

    VkSubmitInfo SubmitInfo{};
    SubmitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    SubmitInfo.commandBufferCount = 1;
    SubmitInfo.pCommandBuffers = &CmdHandle;

    const VkResult Res = Vk.QueueSubmit(GraphicsQueue, 1, &SubmitInfo, FenceHandle);
    if (Res == VK_ERROR_DEVICE_LOST) {
        MarkDeviceLost();
    }
    return Res == VK_SUCCESS;
}

bool FVulkanDevice::SubmitToSwapchain(IRHICommandList* CommandList, IRHISwapchain* Swapchain,
                                      uint32 ImageIndex) {
    if (Device == VK_NULL_HANDLE || CommandList == nullptr || Swapchain == nullptr ||
        CommandList->GetQueueType() != EQueueType::Graphics || bDeviceLost.load()) {
        return false;
    }
    auto* VkCmd = static_cast<FVulkanCommandList*>(CommandList);
    auto* VkSwap = static_cast<FVulkanSwapchain*>(Swapchain);

    VkSemaphore WaitSem = VkSwap->GetCurrentImageAvailableSemaphore();
    VkSemaphore SignalSem = VkSwap->GetRenderFinishedSemaphore(ImageIndex);
    VkFence InFlight = VkSwap->GetCurrentInFlightFence();
    if (WaitSem == VK_NULL_HANDLE || SignalSem == VK_NULL_HANDLE || InFlight == VK_NULL_HANDLE) {
        return false;
    }

    if (Vk.ResetFences(Device, 1, &InFlight) != VK_SUCCESS) return false;

    VkCommandBuffer CmdHandle = VkCmd->GetHandle();
    // Acquire also protects the image's initial layout transition, which may
    // execute before color output. Cover every possible first use in this list.
    const VkPipelineStageFlags WaitStage = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
    VkSubmitInfo SubmitInfo{};
    SubmitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    SubmitInfo.waitSemaphoreCount = 1;
    SubmitInfo.pWaitSemaphores = &WaitSem;
    SubmitInfo.pWaitDstStageMask = &WaitStage;
    SubmitInfo.commandBufferCount = 1;
    SubmitInfo.pCommandBuffers = &CmdHandle;
    SubmitInfo.signalSemaphoreCount = 1;
    SubmitInfo.pSignalSemaphores = &SignalSem;

    const VkResult Res = Vk.QueueSubmit(GraphicsQueue, 1, &SubmitInfo, InFlight);
    if (Res == VK_ERROR_DEVICE_LOST) {
        MarkDeviceLost();
    }
    return Res == VK_SUCCESS;
}

void FVulkanDevice::WaitIdle() {
    if (Device != VK_NULL_HANDLE && Vk.DeviceWaitIdle != nullptr) {
        const VkResult Res = Vk.DeviceWaitIdle(Device);
        if (Res == VK_ERROR_DEVICE_LOST) {
            MarkDeviceLost();
        }
    }
}

bool FVulkanDevice::ResolveTimestamps(uint32 FirstQuery, uint32 QueryCount,
                                      TArray<uint64>& OutTicks) {
    OutTicks.Empty();
    if (!Capabilities.bSupportsTimestamps || TimestampQueryPool == VK_NULL_HANDLE ||
        QueryCount == 0 || FirstQuery >= MaxTimestampQueries ||
        QueryCount > MaxTimestampQueries - FirstQuery) {
        return false;
    }
    OutTicks.SetNum(static_cast<int32>(QueryCount));
    const VkResult Res = Vk.GetQueryPoolResults(
        Device, TimestampQueryPool, FirstQuery, QueryCount,
        static_cast<size_t>(QueryCount) * sizeof(uint64), OutTicks.GetData(), sizeof(uint64),
        VK_QUERY_RESULT_64_BIT);
    if (Res != VK_SUCCESS) OutTicks.Empty();
    return Res == VK_SUCCESS;
}

bool FVulkanDevice::SavePipelineCache(const LString& FilePath) const {
    if (Device == VK_NULL_HANDLE || PipelineCache == VK_NULL_HANDLE || FilePath.IsEmpty()) {
        return false;
    }
    size_t DataSize = 0;
    if (Vk.GetPipelineCacheData(Device, PipelineCache, &DataSize, nullptr) != VK_SUCCESS ||
        DataSize == 0 || DataSize > kMaxPipelineCacheBytes) {
        return false;
    }

    TArray<uint8> FileBytes;
    FileBytes.SetNum(static_cast<int32>(sizeof(FPipelineCacheFileHeader) + DataSize));

    FPipelineCacheFileHeader Header;
    Header.VendorId = PhysicalProps.vendorID;
    Header.DeviceId = PhysicalProps.deviceID;
    Header.DriverVersion = PhysicalProps.driverVersion;
    Header.Validation = Capabilities.bValidationEnabled ? 1u : 0u;
    std::memcpy(Header.PipelineCacheUUID, PhysicalProps.pipelineCacheUUID, VK_UUID_SIZE);
    Header.DataSize = static_cast<uint32>(DataSize);
    if (Vk.GetPipelineCacheData(Device, PipelineCache, &DataSize,
                                FileBytes.GetData() + sizeof(Header)) != VK_SUCCESS) {
        return false;
    }
    Header.DataSize = static_cast<uint32>(DataSize);
    Header.DataHash = CacheDataHash(FileBytes.GetData() + sizeof(Header), DataSize);
    std::memcpy(FileBytes.GetData(), &Header, sizeof(Header));
    FileBytes.SetNum(static_cast<int32>(sizeof(Header) + DataSize));
    const LString Temporary = FilePath + ".tmp";
    if (!FPlatformFile::WriteFile(Temporary, FileBytes) || !FPlatformFile::Rename(Temporary, FilePath)) {
        FPlatformFile::RemoveFile(Temporary);
        return false;
    }
    return true;
}

bool FVulkanDevice::LoadPipelineCache(const LString& FilePath) {
    if (Device == VK_NULL_HANDLE || FilePath.IsEmpty()) {
        LOG(LogRHI, Warning, "Pipeline cache: rejected (device not initialized or empty path)");
        return false;
    }
    const int64 FileSize = FPlatformFile::FileSize(FilePath);
    if (FileSize < static_cast<int64>(sizeof(FPipelineCacheFileHeader)) ||
        static_cast<uint64>(FileSize) > kMaxPipelineCacheBytes + sizeof(FPipelineCacheFileHeader)) {
        LOG(LogRHI, Warning, "Pipeline cache: rejected (invalid file size)");
        return false;
    }
    TArray<uint8> FileBytes;
    if (!FPlatformFile::ReadFile(FilePath, FileBytes) ||
        FileBytes.Num() < static_cast<int32>(sizeof(FPipelineCacheFileHeader))) {
        LOG(LogRHI, Warning, "Pipeline cache: rejected (file read failed or truncated header)");
        return false;
    }

    FPipelineCacheFileHeader Header;
    std::memcpy(&Header, FileBytes.GetData(), sizeof(Header));
    if (Header.Magic != kPipelineCacheMagic || Header.Version != kPipelineCacheVersion ||
        Header.VendorId != PhysicalProps.vendorID || Header.DeviceId != PhysicalProps.deviceID ||
        Header.DriverVersion != PhysicalProps.driverVersion || Header.PointerSize != sizeof(void*) ||
        Header.Validation != (Capabilities.bValidationEnabled ? 1u : 0u) ||
        std::memcmp(Header.PipelineCacheUUID, PhysicalProps.pipelineCacheUUID, VK_UUID_SIZE) != 0 ||
        static_cast<uint64>(FileBytes.Num()) != sizeof(Header) + Header.DataSize ||
        Header.DataSize == 0 ||
        Header.DataHash != CacheDataHash(FileBytes.GetData() + sizeof(Header), Header.DataSize)) {
        LOG(LogRHI, Warning,
            "Pipeline cache: rejected (envelope mismatch for '%s': magic=%x version=%u vendor=%u/%u device=%u/%u "
            "uuid=%d bytes=%d payload=%u checksum=%u/%u)",
            *FilePath, Header.Magic, Header.Version, Header.VendorId, PhysicalProps.vendorID,
            Header.DeviceId, PhysicalProps.deviceID,
            std::memcmp(Header.PipelineCacheUUID, PhysicalProps.pipelineCacheUUID, VK_UUID_SIZE) == 0,
            FileBytes.Num(), Header.DataSize, Header.DataHash,
            CacheDataHash(FileBytes.GetData() + sizeof(Header), FileBytes.Num() - sizeof(Header)));
        return false;
    }
    // vkGetPipelineCacheData bytes are opaque and must be accepted back by the
    // same implementation. Do not impose a vendor payload/header layout here:
    // the envelope already verifies length, checksum, adapter, driver, ABI and layer mode.

    VkPipelineCacheCreateInfo CacheInfo{};
    CacheInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO;
    CacheInfo.initialDataSize = Header.DataSize;
    CacheInfo.pInitialData = FileBytes.GetData() + sizeof(Header);

    VkPipelineCache Loaded = VK_NULL_HANDLE;
    if (Vk.CreatePipelineCache(Device, &CacheInfo, nullptr, &Loaded) != VK_SUCCESS) {
        LOG(LogRHI, Warning, "Pipeline cache: rejected (vkCreatePipelineCache failed)");
        return false;
    }
    if (PipelineCache != VK_NULL_HANDLE) {
        Vk.DestroyPipelineCache(Device, PipelineCache, nullptr);
    }
    PipelineCache = Loaded;
    LOG(LogRHI, Display, "Pipeline cache: loaded %u B", Header.DataSize);
    return true;
}

uint64 FVulkanDevice::GetPipelineCacheSize() const {
    if (Device == VK_NULL_HANDLE || PipelineCache == VK_NULL_HANDLE) {
        return 0;
    }
    size_t DataSize = 0;
    if (Vk.GetPipelineCacheData(Device, PipelineCache, &DataSize, nullptr) != VK_SUCCESS) {
        return 0;
    }
    return static_cast<uint64>(DataSize);
}

void FVulkanDevice::SetObjectDebugName(VkObjectType Type, uint64 Handle, const char* Name) const {
    if (!bHasDebugUtils || Vk.SetDebugUtilsObjectNameEXT == nullptr || Name == nullptr ||
        Device == VK_NULL_HANDLE) {
        return;
    }
    VkDebugUtilsObjectNameInfoEXT Info{};
    Info.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT;
    Info.objectType = Type;
    Info.objectHandle = Handle;
    Info.pObjectName = Name;
    Vk.SetDebugUtilsObjectNameEXT(Device, &Info);
}

VkRenderPass FVulkanDevice::GetOrCreateRenderPass(const FVulkanRenderPassKey& Key) {
    std::lock_guard Lock(CacheMutex);
    for (int32 I = 0; I < RenderPassCache.Num(); ++I) {
        if (RenderPassCache[I].Key == Key) {
            return RenderPassCache[I].Handle;
        }
    }

    TArray<VkAttachmentDescription> Attachments;
    TArray<VkAttachmentReference> ColorRefs;

    for (int32 I = 0; I < Key.ColorFormats.Num(); ++I) {
        VkAttachmentDescription Desc{};
        Desc.format = ToVkFormat(Key.ColorFormats[I]);
        Desc.samples = VK_SAMPLE_COUNT_1_BIT;
        Desc.loadOp = ToVkLoadOp(Key.ColorLoadOps[I]);
        Desc.storeOp = ToVkStoreOp(Key.ColorStoreOps[I]);
        Desc.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        Desc.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        Desc.initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        Desc.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

        VkAttachmentReference Ref{};
        Ref.attachment = static_cast<uint32>(Attachments.Num());
        Ref.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        Attachments.Add(Desc);
        ColorRefs.Add(Ref);
    }

    VkAttachmentReference DepthRef{};
    bool bHasDepth = Key.DepthFormat != EPixelFormat::Unknown;
    if (bHasDepth) {
        VkAttachmentDescription Desc{};
        Desc.format = ToVkFormat(Key.DepthFormat);
        Desc.samples = VK_SAMPLE_COUNT_1_BIT;
        Desc.loadOp = ToVkLoadOp(Key.DepthLoadOp);
        Desc.storeOp = ToVkStoreOp(Key.DepthStoreOp);
        Desc.stencilLoadOp = ToVkLoadOp(Key.DepthLoadOp);
        Desc.stencilStoreOp = ToVkStoreOp(Key.DepthStoreOp);
        Desc.initialLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        Desc.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

        DepthRef.attachment = static_cast<uint32>(Attachments.Num());
        DepthRef.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        Attachments.Add(Desc);
    }

    VkSubpassDescription Subpass{};
    Subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    Subpass.colorAttachmentCount = static_cast<uint32>(ColorRefs.Num());
    Subpass.pColorAttachments = ColorRefs.GetData();
    Subpass.pDepthStencilAttachment = bHasDepth ? &DepthRef : nullptr;

    VkSubpassDependency Dependency{};
    Dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
    Dependency.dstSubpass = 0;
    Dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
                              VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
                              VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
    Dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
                              VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
                              VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
    Dependency.srcAccessMask =
        VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    Dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT |
                               VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
                               VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
                               VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

    VkRenderPassCreateInfo RPInfo{};
    RPInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    RPInfo.attachmentCount = static_cast<uint32>(Attachments.Num());
    RPInfo.pAttachments = Attachments.GetData();
    RPInfo.subpassCount = 1;
    RPInfo.pSubpasses = &Subpass;
    RPInfo.dependencyCount = 1;
    RPInfo.pDependencies = &Dependency;

    VkRenderPass Handle = VK_NULL_HANDLE;
    if (Vk.CreateRenderPass(Device, &RPInfo, nullptr, &Handle) != VK_SUCCESS) {
        return VK_NULL_HANDLE;
    }
    FRenderPassEntry Entry;
    Entry.Key = Key;
    Entry.Handle = Handle;
    RenderPassCache.Add(std::move(Entry));
    return Handle;
}

VkFramebuffer FVulkanDevice::GetOrCreateFramebuffer(const FVulkanFramebufferKey& Key) {
    std::lock_guard Lock(CacheMutex);
    for (int32 I = 0; I < FramebufferCache.Num(); ++I) {
        if (FramebufferCache[I].Key == Key) {
            return FramebufferCache[I].Handle;
        }
    }

    VkFramebufferCreateInfo FBInfo{};
    FBInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    FBInfo.renderPass = Key.RenderPass;
    FBInfo.attachmentCount = static_cast<uint32>(Key.Views.Num());
    FBInfo.pAttachments = Key.Views.GetData();
    FBInfo.width = Key.Width;
    FBInfo.height = Key.Height;
    FBInfo.layers = 1;

    VkFramebuffer Handle = VK_NULL_HANDLE;
    if (Vk.CreateFramebuffer(Device, &FBInfo, nullptr, &Handle) != VK_SUCCESS) {
        return VK_NULL_HANDLE;
    }
    FFramebufferEntry Entry;
    Entry.Key = Key;
    Entry.Handle = Handle;
    FramebufferCache.Add(std::move(Entry));
    return Handle;
}

void FVulkanDevice::NotifyImageViewDestroyed(VkImageView View) {
    if (Device == VK_NULL_HANDLE || View == VK_NULL_HANDLE) {
        return;
    }
    std::lock_guard Lock(CacheMutex);
    for (int32 I = FramebufferCache.Num() - 1; I >= 0; --I) {
        bool bUsesView = false;
        for (int32 V = 0; V < FramebufferCache[I].Key.Views.Num(); ++V) {
            if (FramebufferCache[I].Key.Views[V] == View) {
                bUsesView = true;
                break;
            }
        }
        if (bUsesView) {
            Vk.DestroyFramebuffer(Device, FramebufferCache[I].Handle, nullptr);
            FramebufferCache.RemoveAtSwap(I);
        }
    }
}

VkFormat FVulkanDevice::ToVkFormat(EPixelFormat Format) {
    switch (Format) {
        case EPixelFormat::R8G8B8A8_UNORM:
            return VK_FORMAT_R8G8B8A8_UNORM;
        case EPixelFormat::R8G8B8A8_SRGB:
            return VK_FORMAT_R8G8B8A8_SRGB;
        case EPixelFormat::B8G8R8A8_UNORM:
            return VK_FORMAT_B8G8R8A8_UNORM;
        case EPixelFormat::B8G8R8A8_SRGB:
            return VK_FORMAT_B8G8R8A8_SRGB;
        case EPixelFormat::R16G16B16A16_SFLOAT:
            return VK_FORMAT_R16G16B16A16_SFLOAT;
        case EPixelFormat::R32_SFLOAT:
            return VK_FORMAT_R32_SFLOAT;
        case EPixelFormat::D24_UNORM_S8_UINT:
            return VK_FORMAT_D24_UNORM_S8_UINT;
        case EPixelFormat::D16_UNORM:
            return VK_FORMAT_D16_UNORM;
        case EPixelFormat::D32_SFLOAT:
            return VK_FORMAT_D32_SFLOAT;
        case EPixelFormat::ASTC_4x4_UNORM:
            return VK_FORMAT_ASTC_4x4_UNORM_BLOCK;
        case EPixelFormat::ASTC_4x4_SRGB:
            return VK_FORMAT_ASTC_4x4_SRGB_BLOCK;
        case EPixelFormat::ASTC_6x6_UNORM:
            return VK_FORMAT_ASTC_6x6_UNORM_BLOCK;
        case EPixelFormat::ASTC_6x6_SRGB:
            return VK_FORMAT_ASTC_6x6_SRGB_BLOCK;
        case EPixelFormat::ASTC_8x8_UNORM:
            return VK_FORMAT_ASTC_8x8_UNORM_BLOCK;
        case EPixelFormat::ASTC_8x8_SRGB:
            return VK_FORMAT_ASTC_8x8_SRGB_BLOCK;
        case EPixelFormat::Unknown:
        default:
            return VK_FORMAT_UNDEFINED;
    }
}

EPixelFormat FVulkanDevice::FromVkFormat(VkFormat Format) {
    switch (Format) {
        case VK_FORMAT_R8G8B8A8_UNORM:
            return EPixelFormat::R8G8B8A8_UNORM;
        case VK_FORMAT_R8G8B8A8_SRGB:
            return EPixelFormat::R8G8B8A8_SRGB;
        case VK_FORMAT_B8G8R8A8_UNORM:
            return EPixelFormat::B8G8R8A8_UNORM;
        case VK_FORMAT_B8G8R8A8_SRGB:
            return EPixelFormat::B8G8R8A8_SRGB;
        case VK_FORMAT_R16G16B16A16_SFLOAT:
            return EPixelFormat::R16G16B16A16_SFLOAT;
        case VK_FORMAT_R32_SFLOAT:
            return EPixelFormat::R32_SFLOAT;
        case VK_FORMAT_D24_UNORM_S8_UINT:
            return EPixelFormat::D24_UNORM_S8_UINT;
        case VK_FORMAT_D32_SFLOAT:
            return EPixelFormat::D32_SFLOAT;
        case VK_FORMAT_ASTC_4x4_UNORM_BLOCK:
            return EPixelFormat::ASTC_4x4_UNORM;
        case VK_FORMAT_ASTC_4x4_SRGB_BLOCK:
            return EPixelFormat::ASTC_4x4_SRGB;
        case VK_FORMAT_ASTC_6x6_UNORM_BLOCK:
            return EPixelFormat::ASTC_6x6_UNORM;
        case VK_FORMAT_ASTC_6x6_SRGB_BLOCK:
            return EPixelFormat::ASTC_6x6_SRGB;
        case VK_FORMAT_ASTC_8x8_UNORM_BLOCK:
            return EPixelFormat::ASTC_8x8_UNORM;
        case VK_FORMAT_ASTC_8x8_SRGB_BLOCK:
            return EPixelFormat::ASTC_8x8_SRGB;
        default:
            return EPixelFormat::Unknown;
    }
}
