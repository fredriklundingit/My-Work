#pragma once
#include "Scene/SceneUtil.h"

#include <d3d11.h>
#include <vector>
#include <tge/graphics/Camera.h>
#include <tge/Math/Vector2.h>
#include <tge/Math/Vector3.h>
#include <wrl/client.h>

namespace Tga
{
    class ModelShader;
}

using Microsoft::WRL::ComPtr;

namespace NCE
{
    struct RenderCommand;
}

class TerrainMap
{
public:
    TerrainMap() = default;
    ~TerrainMap() = default;

    void Init(const Tga::Vector2i& aViewPortResolution);
    void ReadbackFromStagingTextures(ID3D11Texture2D* positionStaging, ID3D11Texture2D* normalStaging, Tga::Vector2i viewportSize);

    Tga::Vector3f GetPositionAtViewportPixel(int x, int y) const;
    Tga::Vector3f GetNormalAtViewportPixel(int x, int y) const;
    Tga::Vector2i GetViewportSize() const { return myViewportSize; }

    bool HasData() const { return myHasData; }

private:
    void ReadPositions(ID3D11Texture2D* source);
    void ReadNormals(ID3D11Texture2D* source);

    std::vector<Tga::Vector3f> myCachedPositions;
    std::vector<Tga::Vector3f> myCachedNormals;

    Tga::Vector2i myViewportSize{};
    bool myHasData = false;
};

