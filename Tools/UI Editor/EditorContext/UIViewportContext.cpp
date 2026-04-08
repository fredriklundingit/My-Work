#include "stdafx.h"
#include "UIViewportContext.h"

#include <tge/graphics/DX11.h>
#include <tge/graphics/GraphicsEngine.h>
#include <tge/engine.h>
#include <imgui.h>
#include "../Render/CommonRender.h"

using namespace Tga;

void UIViewportContext::Init()
{
    myCamera.Init(Tga::Camera::ProjectionType::Ortographic);
    RecreateRenderTarget({ 1920.f, 1080.f });
}

void UIViewportContext::RecreateRenderTarget(const Tga::Vector2f aRefRes)
{
    myLastRefRes = aRefRes;
    Tga::Vector2ui res = {
        static_cast<unsigned int>(aRefRes.x),
        static_cast<unsigned int>(aRefRes.y)
    };

    myRenderTarget = RenderTarget::Create(
        res,
        DXGI_FORMAT_R8G8B8A8_TYPELESS,
        DXGI_FORMAT_R8G8B8A8_UNORM_SRGB,
        DXGI_FORMAT_R8G8B8A8_UNORM);

    myDepth = DepthBuffer::Create(res);
    myIdTarget = RenderTarget::Create(res, DXGI_FORMAT_R32G32B32A32_UINT);
    myCamera.InitUiCamera(Camera::ProjectionType::Ortographic, aRefRes.x, aRefRes.y);
}

void UIViewportContext::SetupUIIdPass(ID3D11Buffer* aIdConstantBuffer)
{
    myIdTarget.Clear();
    myDepth.Clear(1.0f, 0);
    myIdTarget.SetAsActiveTarget(&myDepth);

    DX11::Context->VSSetConstantBuffers(13, 1, &aIdConstantBuffer);
    DX11::Context->PSSetConstantBuffers(13, 1, &aIdConstantBuffer);
}

void UIViewportContext::EndDrawUI(ID3D11Buffer* aOutlineConstantBuffer, FullscreenEffect& aOutlineEffect)
{
    myRenderTarget.SetAsActiveTarget(&myDepth);
    DX11::Context->VSSetConstantBuffers(13, 1, &aOutlineConstantBuffer);
    DX11::Context->PSSetConstantBuffers(13, 1, &aOutlineConstantBuffer);
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(DX11::Context->Map(aOutlineConstantBuffer, 0,
        D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
    {
        INFO_PRINT("Error in EndDrawUI!");
        return;
    }
    SelectionOutlineConstantBuffer* data = static_cast<SelectionOutlineConstantBuffer*>(mapped.pData);
    data->r = 0; data->g = 0; data->b = 255; data->a = 1;
    DX11::Context->Unmap(aOutlineConstantBuffer, 0);
    myIdTarget.SetAsResourceOnSlot(1);
    aOutlineEffect.Render();
    ID3D11ShaderResourceView* nullSRV = nullptr;
    DX11::Context->PSSetShaderResources(1, 1, &nullSRV);
    DX11::BackBuffer->SetAsActiveTarget();
}

void UIViewportContext::ClearDepth()
{
    myDepth.Clear();
}

UILetterboxLayout UIViewportContext::DrawLetterboxed() const
{
    ImVec2 availSize = ImGui::GetContentRegionAvail();

    const float scaleX = availSize.x / myLastRefRes.x;
    const float scaleY = availSize.y / myLastRefRes.y;
    const float scale = std::min(scaleX, scaleY);
    const float drawW = myLastRefRes.x * scale;
    const float drawH = myLastRefRes.y * scale;
    const float offX = (availSize.x - drawW) * 0.5f;
    const float offY = (availSize.y - drawH) * 0.5f;

    ImVec2 canvasPos = ImGui::GetCursorScreenPos();
    ImGui::GetWindowDrawList()->AddRectFilled(
        canvasPos,
        ImVec2(canvasPos.x + availSize.x, canvasPos.y + availSize.y),
        IM_COL32(30, 30, 30, 255));

    ImGui::SetCursorPos(ImVec2(
        ImGui::GetCursorPosX() + offX,
        ImGui::GetCursorPosY() + offY));

    ImGui::Image(
        (ImTextureID)myRenderTarget.GetShaderResourceView(),
        ImVec2(drawW, drawH));

    return { drawW, drawH, offX, offY, scale };
}

Tga::Vector2ui UIViewportContext::GetRefResAsUint() const
{
    return {
        static_cast<unsigned int>(myLastRefRes.x),
        static_cast<unsigned int>(myLastRefRes.y)
    };
}
