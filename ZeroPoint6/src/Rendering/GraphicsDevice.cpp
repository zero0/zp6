//
// Created by phosg on 1/31/2022.
//
#include "Core/Allocator.h"

#include "Engine/MemoryLabels.h"

#include "Rendering/GraphicsDevice.h"

namespace
{
    enum class RenderingApi
    {
        Unknown,
        Vulkan,
        D3D12,
    };

    constexpr RenderingApi RenderingApi_Unknown = RenderingApi::Unknown;
    constexpr RenderingApi RenderingApi_Vulkan = RenderingApi::Vulkan;
    constexpr RenderingApi RenderingApi_D3D12 = RenderingApi::D3D12;
} // namespace

#include "Rendering/RenderingApi.inl"

#define ZP_RENDERING_API_VULKAN ZP_RENDERING_API == RenderingApi::Vulkan
#define ZP_RENDERING_API_D3D12  ZP_RENDERING_API == RenderingApi::D3D12

#include "Rendering/D3D12/D3D12GraphicsDevice.h"
#include "Rendering/Vulkan/VulkanGraphicsDevice.h"

namespace zp
{
    GraphicsDevice* CreateGraphicsDevice( MemoryLabel memoryLabel, const GraphicsDeviceDesc& desc )
    {
        if constexpr( ZP_RENDERING_API_VULKAN )
            return internal::CreateVulkanGraphicsDevice( memoryLabel, desc );
        else if constexpr( ZP_RENDERING_API_D3D12 )
            return internal::CreateD3D12GraphicsDevice( memoryLabel, desc );
        else
            ZP_INVALID_CODE_PATH_MSG( "No Graphics API Defined" );
        return nullptr;
    }

    void DestroyGraphicsDevice( GraphicsDevice* graphicsDevice )
    {
        if constexpr( ZP_RENDERING_API_VULKAN )
            internal::DestroyVulkanGraphicsDevice( graphicsDevice );
        else if constexpr( ZP_RENDERING_API_D3D12 )
            internal::DestroyD3D12GraphicsDevice( graphicsDevice );
        else
            ZP_INVALID_CODE_PATH_MSG( "No Graphics API Defined" );
    }
} // namespace zp
