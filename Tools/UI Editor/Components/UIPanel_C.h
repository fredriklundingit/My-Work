#pragma once
#include <tge/components/Component.h>
#include <tge/scene/ScenePropertyTypes.h>

class UIImage_C;

class UIPanel_C : public Component
{
public:
    void Setup(const Tga::UITransformData& aTransform, const Tga::UIPanelData& aPanel);
    void Init() override;
    void Update(float aDeltaTime) override;

    const Tga::SpriteSharedData& GetSharedData() const { return mySharedData; }
    Tga::Sprite3DInstanceData    GetInstanceData() const { return myInstanceData; }
    int                          GetSortOrder() const { return mySortOrder; }
    bool                         IsVisible() const { return myVisible; }

    void                         SetVisible(bool aVisible) { myVisible = aVisible; }

private:
    void UpdateTransform();

    Tga::SpriteSharedData       mySharedData;
    Tga::Sprite3DInstanceData   myInstanceData;
    Tga::UITransformData        myTransformData;
    Tga::UIPanelData            myPanelData;
    int                         mySortOrder = 0;
    bool myVisible = true;
};