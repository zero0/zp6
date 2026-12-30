//
// Created by phosg on 12/29/2026.
//

#ifndef ZP_D3D12GRAPHICSDEVICE_H
#define ZP_D3D12GRAPHICSDEVICE_H

#include "Core/Types.h"
#include "Core/Common.h"

#include "Rendering/GraphicsDevice.h"

namespace zp
{
    namespace internal
    {
        GraphicsDevice* CreateD3D12GraphicsDevice( MemoryLabel memoryLabel, const GraphicsDeviceDesc& desc ) { return nullptr; }

        void DestroyD3D12GraphicsDevice( GraphicsDevice* graphicsDevice ) {}
    }
}

#endif // ZP_D3D12GRAPHICSDEVICE_H
