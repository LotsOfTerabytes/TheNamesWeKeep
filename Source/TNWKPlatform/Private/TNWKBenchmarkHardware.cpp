#include "TNWKBenchmarkHardware.h"

#include "DynamicRHI.h"
#include "HAL/PlatformMemory.h"
#include "RHIGlobals.h"
#include "RHIStats.h"

#if PLATFORM_WINDOWS
#include "ID3D12DynamicRHI.h"
#endif

FTNWKBenchmarkHardware ReadBenchmarkHardware()
{
    FTNWKBenchmarkHardware Hardware;
    Hardware.VendorId = GRHIVendorId;
    Hardware.DedicatedVideoBytes = GRHIGlobals.GpuInfo.DedicatedVideoMemory;
    Hardware.SystemMemoryBytes = FPlatformMemory::GetConstants().TotalPhysical;
    Hardware.bSupportsNaniteAndVirtualShadows =
        GMaxRHIFeatureLevel >= ERHIFeatureLevel::SM6 && GRHISupportsAtomicUInt64;

#if PLATFORM_WINDOWS
    if (IsRHID3D12())
    {
        FTextureMemoryStats Memory;
        RHIGetTextureMemoryStats(Memory);
        if (Memory.SharedSystemMemory > 0)
        {
            Hardware.SharedVideoBytes = static_cast<uint64>(Memory.SharedSystemMemory);
        }

        if (ID3D12Device* Device = GetID3D12DynamicRHI()->RHIGetDevice(0))
        {
            // Shader model 6.4 exposes packed dot products. XeSS runtime support is checked separately.
            D3D12_FEATURE_DATA_SHADER_MODEL ShaderModel{D3D_SHADER_MODEL_6_4};
            Hardware.bSupportsDP4a = SUCCEEDED(Device->CheckFeatureSupport(
                D3D12_FEATURE_SHADER_MODEL, &ShaderModel, sizeof(ShaderModel))) &&
                ShaderModel.HighestShaderModel >= D3D_SHADER_MODEL_6_4;
        }
    }
#endif

    return Hardware;
}
