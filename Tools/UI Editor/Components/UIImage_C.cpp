#include "stdafx.h"
#include "UIImage_C.h"

#include "tge/texture/TextureManager.h"
#include "tge/ui/UIUtilities.h"

void UIImage_C::Init()
{

}

void UIImage_C::Update(float aDeltaTime)
{
    aDeltaTime;
    UpdateTransform();
}

void UIImage_C::Setup(const Tga::UITransformData& aTransform, const Tga::UIImageData& aImage)
{
    Tga::TextureManager& textureManager = Tga::Engine::GetInstance()->GetTextureManager();
    mySortOrder = aTransform.sortOrder;

    if (!aImage.texture.IsEmpty())
    {
        mySharedData.myTexture = textureManager.GetTexture(aImage.texture.GetString());
    }
    else
    {
        mySharedData.myTexture = textureManager.GetWhiteSquareTexture();
    }

    mySharedData.isBillboard = false;
    mySharedData.rasterizerState = Tga::RasterizerState::NoFaceCulling;
    mySharedData.blendState = Tga::BlendState::AlphaBlend;
    mySharedData.depthStencilState = Tga::DepthStencilState::ReadOnlyLessOrEqual;
    mySharedData.samplerFilter = Tga::SamplerFilter::Trilinear;
    myInstanceData.myColor = aImage.color;
    myTransformData = aTransform;
    myImageData = aImage;

    UpdateTransform();
}

void UIImage_C::UpdateTransform()
{
    if (!myVisible)
    {
        myInstanceData.myColor.myA = 0.f;
        return;
    }

    Tga::TRS trs;
    Tga::Vector3f pos = myHasPositionOverride ? Tga::Vector3f{ myPositionOverride.x, myPositionOverride.y, 0.f } : NCE::GetUIWorldPosition(myGameObject);
    trs.translation = { pos.x, pos.y, static_cast<float>(myTransformData.sortOrder) * 0.1f };
    trs.rotation = { 0.f, 0.f, NCE::GetUIWorldRotationDeg(myGameObject) };
    trs.scale = {
        (myImageData.flipX ? -1.f : 1.f) * myAnimatedScale.x,
        (myImageData.flipY ? -1.f : 1.f) * myAnimatedScale.y,
        1.f
    };
    myInstanceData.myTransform = Tga::SpriteTransformFromTRS(trs, myTransformData.size, myTransformData.pivot);
}

void UIImage_C::SetColor(const Tga::Color& aColor)
{
    myInstanceData.myColor = aColor;
}

void UIImage_C::SetTexture(const Tga::StringId& aTexture)
{
    if (aTexture.IsEmpty()) return;

    auto* tex = Tga::Engine::GetInstance()->GetTextureManager().GetTexture(aTexture.GetString());
    mySharedData.myTexture = tex;
}

void UIImage_C::SetScale(Tga::Vector2f aScale)
{
    myAnimatedScale = aScale;
}

void UIImage_C::SetPosition(Tga::Vector2f aPosition)
{
    Tga::Vector3f current = myGameObject->GetPosition();
    myGameObject->SetPosition({ aPosition.x, aPosition.y, current.z });
}

void UIImage_C::SetRotation(float aRotationDeg)
{
    myGameObject->SetRotation({ 0.f, 0.f, aRotationDeg });
}

void UIImage_C::SetSize(Tga::Vector2f aSize)
{
    myTransformData.size = aSize;
}

void UIImage_C::SetCustomShader(const Tga::SpriteShader* aShader)
{
    mySharedData.myCustomShader = aShader;
    myHasCustomShader = aShader != nullptr;
}

void UIImage_C::SetShaderParam(Tga::Vector4f aParam)
{
    myShaderParam = aParam;
}

void UIImage_C::SetPositionOverride(Tga::Vector2f aPosition)
{
    myPositionOverride = aPosition;
    myHasPositionOverride = true;
}

void UIImage_C::SetSortOrder(int aSortOrder)
{
    mySortOrder = aSortOrder;
    myTransformData.sortOrder = aSortOrder;
}

void UIImage_C::ClearPositionOverride()
{
    myHasPositionOverride = false;
}

Tga::Vector2f UIImage_C::GetPosition() const
{
    auto pos = myGameObject->GetPosition();
    return { pos.x, pos.y };
}

float UIImage_C::GetRotation() const
{
    return myGameObject->GetTransform().GetRotationAsQuaternion().GetYawPitchRoll().z;
}