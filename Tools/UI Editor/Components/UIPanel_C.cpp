#include "stdafx.h"
#include "UIPanel_C.h"
#include <tge/Engine.h>
#include <tge/texture/TextureManager.h>
#include "../../ui/UIUtilities.h"

void UIPanel_C::Setup(const Tga::UITransformData& aTransform, const Tga::UIPanelData& aPanel)
{
    myTransformData = aTransform;
    myPanelData = aPanel;
    mySortOrder = aTransform.sortOrder;

    Tga::TextureManager& textureManager = Tga::Engine::GetInstance()->GetTextureManager();

    mySharedData.isBillboard = false;
    mySharedData.rasterizerState = Tga::RasterizerState::NoFaceCulling;
    mySharedData.blendState = Tga::BlendState::AlphaBlend;
    mySharedData.depthStencilState = Tga::DepthStencilState::ReadOnlyLessOrEqual;
    mySharedData.samplerFilter = Tga::SamplerFilter::Trilinear;

    if (!aPanel.backgroundTexture.IsEmpty())
    {
        mySharedData.myTexture = textureManager.GetTexture(aPanel.backgroundTexture.GetString());
    }
    else
    {
        mySharedData.myTexture = textureManager.GetWhiteSquareTexture();
    }

    myInstanceData.myColor = aPanel.backgroundColor;
    myInstanceData.mySize = aTransform.size;
}

void UIPanel_C::Init()
{
    UpdateTransform();
}

void UIPanel_C::Update(float)
{
    UpdateTransform();
}

void UIPanel_C::UpdateTransform()
{
    if (!myVisible)
    {
        myInstanceData.myColor.myA = 0.f;
        return;
    }

    Tga::TRS trs;
    Tga::Vector3f pos = NCE::GetUIWorldPosition(myGameObject);
    trs.translation = { pos.x, pos.y, static_cast<float>(myTransformData.sortOrder) * 0.1f };
    trs.rotation = { 0.f, 0.f, NCE::GetUIWorldRotationDeg(myGameObject) };
    trs.scale = { 1.f, 1.f, 1.f };
    myInstanceData.myTransform = Tga::SpriteTransformFromTRS(trs, myTransformData.size, myTransformData.pivot);
    myInstanceData.mySize = myTransformData.size;
}