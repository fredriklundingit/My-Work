#pragma once
#include "tge/ui/UIUtilities.h"
#include <tge/components/Component.h>
#include <tge/scene/ScenePropertyTypes.h>
#include <functional>

class UIImage_C;

class UIToggle_C : public Component, public InputObserver
{
public:
    void Init() override;
    void Update(float aDeltaTime) override;
    void Setup(const Tga::UITransformData& aTransform, const Tga::UIToggleData& aToggle, Tga::Vector2f aRefRes);
    void SetImages(const std::shared_ptr<UIImage_C>& aBackground, const std::shared_ptr<UIImage_C>& aCheckmark);
    void ReceiveInput(InputEvent anEvent, const std::any& someData) override;
    void RegisterInput() override;
    void UnregisterInput() override;

    void SetOnValueChanged(const std::function<void(bool)>& aCallback) { myOnValueChanged = aCallback; }
    void SetValue(bool aValue);
    void SetVisible(bool aVisible) { myTransformData.visible = aVisible; }

    bool          GetValue()     const { return myValue; }
    int           GetSortOrder() const { return myTransformData.sortOrder; }
    bool          IsVisible()    const { return myTransformData.visible; }
    Tga::Vector2f GetCenter()    const;
    Tga::Vector2f GetSize()      const { return myTransformData.size; }
    Tga::Vector2f GetHitSize()   const { return myHitSize; }
    float         GetRotation()  const { return NCE::GetUIWorldRotationRad(myGameObject); }

private:
    void UpdateTransform() const;
    void ApplyState() const;

    Tga::UIToggleData    myData = {};
    Tga::UITransformData myTransformData = {};
    Tga::Vector2f        myHitSize = {};
    Tga::Vector2f        myCheckmarkSize = {};
    Tga::Vector2f        myRefRes = {};
    bool                 myValue = false;

    std::weak_ptr<UIImage_C>  myBackgroundImage;
    std::weak_ptr<UIImage_C>  myCheckmarkImage;

    std::function<void(bool)> myOnValueChanged;
};