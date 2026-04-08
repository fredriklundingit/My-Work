#pragma once
#include <tge/ui/UIAnimatable.h>
#include <tge/components/Component.h>
#include <tge/scene/ScenePropertyTypes.h>

class UIImage_C : public Component, public Tga::UIAnimatable
{
public:
    UIImage_C()           = default;
    ~UIImage_C() override = default;

    void Init() override;
    void Update(float aDeltaTime) override;

    void Setup(const Tga::UITransformData& aTransform, const Tga::UIImageData& aImage);
    void UpdateTransform();

    const Tga::SpriteSharedData&        GetSharedData() const { return mySharedData; }
    const Tga::Sprite3DInstanceData&    GetInstanceData() const { return myInstanceData; }
    int                                 GetSortOrder() const { return mySortOrder; }
    bool                                IsVisible() const { return myVisible; }

    void SetVisible(bool aVisible) { myVisible = aVisible; }
    void SetTexture(const Tga::StringId& aTexture);
    void SetColor(const Tga::Color& aColor)         override;
    void SetSize(Tga::Vector2f aSize)               override;
    void SetScale(Tga::Vector2f aScale)             override;
    void SetPosition(Tga::Vector2f aPosition)       override;
    void SetRotation(float aRotationDeg)            override;
    void SetCustomShader(const Tga::SpriteShader* aShader);
    void SetShaderParam(Tga::Vector4f aParam);
    void SetPositionOverride(Tga::Vector2f aPosition);
    void SetSortOrder(int aSortOrder);
    void ClearPositionOverride();

    Tga::Color    GetColor()    const override { return myInstanceData.myColor; }
    Tga::Vector2f GetSize()     const override { return myTransformData.size; }
    Tga::Vector2f GetScale()    const override { return myAnimatedScale; }
    Tga::Vector2f GetPosition() const override;
    float         GetRotation() const override;
    Tga::Vector4f GetShaderParam() const { return myShaderParam; }
    bool HasCustomShader() const { return myHasCustomShader; }

private:
    Tga::SpriteSharedData       mySharedData = {};
    Tga::Sprite3DInstanceData   myInstanceData = {};
    Tga::UITransformData        myTransformData;
    Tga::UIImageData            myImageData;
    Tga::Vector4f               myShaderParam = { 0.f, 0.f, 0.f, 0.f };
    Tga::Vector2f               myAnimatedScale = { 1.f, 1.f };
    Tga::Vector2f               myPositionOverride = {};
    int                         mySortOrder = 0;
    bool                        myHasCustomShader = false;
    bool                        myVisible = true;
    bool                        myHasPositionOverride = false;
};