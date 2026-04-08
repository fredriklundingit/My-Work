#include "stdafx.h"
#include "TerrainMap.h"

#include "Tools/Viewport/Viewport.h"

#include <tge/graphics/DX11.h>
#include <tge/engine.h>
#include <tge/graphics/GraphicsEngine.h>
#include <tge/shaders/ModelShader.h>

#include <utility>

void TerrainMap::Init(const Tga::Vector2i& aViewPortResolution)
{
    myViewportSize = aViewPortResolution;

    // Resize cached data:
    int totalPixels = aViewPortResolution.x * aViewPortResolution.y;
    myCachedPositions.resize(totalPixels);
    myCachedNormals.resize(totalPixels);

}

void TerrainMap::ReadbackFromStagingTextures(ID3D11Texture2D* positionStaging,ID3D11Texture2D* normalStaging,Tga::Vector2i viewportSize)
{
    if (!positionStaging || !normalStaging)
    {
        ERROR_PRINT("TerrainMap::ReadbackFromStagingTextures - null staging textures!");
        return;
    }

    D3D11_TEXTURE2D_DESC posDesc;
    positionStaging->GetDesc(&posDesc);

    if (std::cmp_not_equal(posDesc.Width, viewportSize.x) || std::cmp_not_equal(posDesc.Height, viewportSize.y))
    {
        ERROR_PRINT("TerrainMap: Staging texture size mismatch! Texture: %dx%d, Expected: %dx%d",
            posDesc.Width, posDesc.Height, viewportSize.x, viewportSize.y);
        return;
    }

    // Resize if viewport size changed:
    if (myViewportSize.x != viewportSize.x || myViewportSize.y != viewportSize.y)
    {
        myViewportSize = viewportSize;

        int totalPixels = viewportSize.x * viewportSize.y;
        myCachedPositions.resize(totalPixels);
        myCachedNormals.resize(totalPixels);

        INFO_PRINT("TerrainMap resized to %dx%d (%d pixels)",
            viewportSize.x, viewportSize.y, totalPixels);
    }

    // Read from staging textures to CPU:
    ReadPositions(positionStaging);
    ReadNormals(normalStaging);

    myHasData = true;

    int validCount = 0;
    for (const auto& pos : myCachedPositions)
    {
        // TODO: Update this check once we know what sky looks like!
        if (pos.LengthSqr() > 0.01f)
            validCount++;
    }
}

void TerrainMap::ReadPositions(ID3D11Texture2D* source)
{
    auto* context = Tga::DX11::Context;

    D3D11_MAPPED_SUBRESOURCE mapped;
    HRESULT hr = context->Map(source, 0, D3D11_MAP_READ, 0, &mapped);

    if (FAILED(hr))
    {
        ERROR_PRINT("Failed to map position staging texture");
        return;
    }

    // Position is R32G32B32A32_FLOAT (4 floats per pixel)
    const float* srcData = static_cast<const float*>(mapped.pData);

    for (int y = 0; y < myViewportSize.y; y++)
    {
        for (int x = 0; x < myViewportSize.x; x++)
        {
            int index = y * myViewportSize.x + x;
            int srcIndex = (y * (mapped.RowPitch / sizeof(float))) + (x * 4);

            float px = srcData[srcIndex + 0];
            float py = srcData[srcIndex + 1];
            float pz = srcData[srcIndex + 2];

            myCachedPositions[index] = Tga::Vector3f(px, py, pz);
        }
    }

    context->Unmap(source, 0);
}

void TerrainMap::ReadNormals(ID3D11Texture2D* source)
{
    auto* context = Tga::DX11::Context;

    D3D11_MAPPED_SUBRESOURCE mapped;
    HRESULT hr = context->Map(source, 0, D3D11_MAP_READ, 0, &mapped);

    if (FAILED(hr))
    {
        ERROR_PRINT("Failed to map normal staging texture");
        return;
    }

    // Normal is R10G10B10A2_UNORM (packed into 32-bit uint)
    const uint32_t* srcData = static_cast<const uint32_t*>(mapped.pData);

    for (int y = 0; y < myViewportSize.y; y++)
    {
        for (int x = 0; x < myViewportSize.x; x++)
        {
            int index = y * myViewportSize.x + x;
            int srcIndex = (y * (mapped.RowPitch / sizeof(uint32_t))) + x;

            uint32_t packed = srcData[srcIndex];

            // Unpack R10G10B10A2:
            uint32_t r = (packed >> 0) & 0x3FF;  // 10 bits
            uint32_t g = (packed >> 10) & 0x3FF;  // 10 bits
            uint32_t b = (packed >> 20) & 0x3FF;  // 10 bits

            // Convert from 0-1023 to 0.0-1.0:
            float nx = r / 1023.0f;
            float ny = g / 1023.0f;
            float nz = b / 1023.0f;

            // GBuffer stores normals as (normal * 0.5 + 0.5), so reverse that:
            nx = (nx * 2.0f) - 1.0f;
            ny = (ny * 2.0f) - 1.0f;
            nz = (nz * 2.0f) - 1.0f;

            myCachedNormals[index] = Tga::Vector3f(nx, ny, nz);
        }
    }

    context->Unmap(source, 0);
}

Tga::Vector3f TerrainMap::GetPositionAtViewportPixel(int x, int y) const
{
    if (!myHasData)
    {
        return Tga::Vector3f(0, 0, 0);
    }

    if (x < 0 || x >= myViewportSize.x || y < 0 || y >= myViewportSize.y)
    {
        return Tga::Vector3f(0, 0, 0);
    }

    int index = y * myViewportSize.x + x;

    if (index < 0 || index >= myCachedPositions.size())
    {
        return Tga::Vector3f(0, 0, 0);
    }

    return myCachedPositions[index];
}

Tga::Vector3f TerrainMap::GetNormalAtViewportPixel(int x, int y) const
{
    if (!myHasData)
    {
        return Tga::Vector3f(0, 1, 0);
    }

    if (x < 0 || x >= myViewportSize.x || y < 0 || y >= myViewportSize.y)
    {
        return Tga::Vector3f(0, 1, 0);
    }

    int index = y * myViewportSize.x + x;

    if (index < 0 || index >= myCachedNormals.size())
    {
        return Tga::Vector3f(0, 1, 0);
    }

    return myCachedNormals[index];
}