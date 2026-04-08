#pragma once
#include <tge/ui/UIAnimatable.h>
#include <tge/components/Component.h>
#include <tge/text/text.h>
#include <tge/sprite/sprite.h>
#include <tge/math/Color.h>
#include <tge/scene/ScenePropertyTypes.h>
#include <vector>

class UIText_C : public Component, public Tga::UIAnimatable
{
public:
    void Setup(const Tga::UITextData& aTextData, const Tga::UITransformData& aTransformData);
    void Update(float aDeltaTime) override;

    void SetColor(const Tga::Color& aColor)   override;
    void SetSize(Tga::Vector2f aSize)         override;
    void SetScale(Tga::Vector2f aScale)       override;
    void SetPosition(Tga::Vector2f aPosition) override;
    void SetRotation(float aRotationDeg)      override;
    Tga::Color    GetColor()    const override { return myTextData.color; }
    Tga::Vector2f GetSize()     const override { return myTransformData.size; }
    Tga::Vector2f GetScale()    const override { return myAnimatedScale; }
    Tga::Vector2f GetPosition() const override { return { myAnimatedOffset.x, myAnimatedOffset.y }; }
    float         GetRotation() const override { return myAnimatedRotation; }

    const std::vector<Tga::Sprite3DInstanceData>& GetGlyphInstances() const { return myGlyphInstances; }
    const Tga::SpriteSharedData& GetSharedData() const { return mySharedData; }
    const Tga::TextureResource* GetFontTexture() const;
    int  GetSortOrder() const { return myTransformData.sortOrder; }
    bool IsVisible()    const { return myTransformData.visible; }
    void SetText(const std::string& aText);
    void SetVisible(bool aVisible);

private:
    struct BakedGlyph
    {
        Tga::Vector2f localOffset;
        Tga::Vector2f size;
        Tga::Vector2f uvStart;
        Tga::Vector2f uvEnd;
    };

    void BakeLayout();
    void RebuildTransforms();

    Tga::UITextData      myTextData;
    Tga::UITransformData myTransformData;
    Tga::Font            myFont;
    Tga::SpriteSharedData mySharedData;

    // Animated overrides
    Tga::Vector2f myAnimatedScale = { 1.f, 1.f };
    Tga::Vector2f myAnimatedOffset = { 0.f, 0.f };
    float         myAnimatedRotation = 0.f;

    // Dirty tracking for animated values
    Tga::Vector2f myLastAnimatedScale = { 1.f, 1.f };
    Tga::Vector2f myLastAnimatedOffset = { 0.f, 0.f };
    float         myLastAnimatedRotation = 0.f;

    std::vector<BakedGlyph>            myBakedGlyphs;
    bool                               myLayoutDirty = true;
    Tga::Vector3f                      myLastWorldPos = {};
    float                              myLastWorldRot = 0.f;
    std::vector<Tga::Sprite3DInstanceData> myGlyphInstances;
};