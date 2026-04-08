#pragma once
#include "tge/ui/UIUtilities.h"
#include <tge/components/Component.h>
#include <tge/scene/ScenePropertyTypes.h>
#include <functional>

class UIImage_C;

class UISlider_C : public Component, public InputObserver
{
public:
    void Init() override;
    void Update(float aDeltaTime) override;
    void Setup(const Tga::UITransformData& aTransform, const Tga::UISliderData& aSlider, Tga::Vector2f aRefRes);
    void SetImages(const std::shared_ptr<UIImage_C>& aTrack, const std::shared_ptr<UIImage_C>& aFill, const std::shared_ptr<UIImage_C>& aHandle);
    void ReceiveInput(InputEvent anEvent, const std::any& someData) override;
    void RegisterInput() override;
    void UnregisterInput() override;

    void SetOnValueChanged(const std::function<void(float)>& aCallback) { myOnValueChanged = aCallback; }
    void SetValue(float aValue);
    void SetVisible(const bool aVisible) { myTransformData.visible = aVisible; }

    float         GetValue()        const { return myValue; }
    int           GetSortOrder()    const { return myTransformData.sortOrder; }
    Tga::Vector2f GetCenter()       const;
    Tga::Vector2f GetHandleCenter() const;
    Tga::Vector2f GetSize()         const { return myTransformData.size; }
    Tga::Vector2f GetHitSize()      const { return myHitSize; }
    Tga::Vector2f GetHandleSize()   const { return myData.handleSize; }
    Tga::Vector2f GetHandleHitSize()const { return myHandleHitSize; }
    float         GetRotation()     const { return NCE::GetUIWorldRotationRad(myGameObject); }
    bool          IsVisible()       const { return myTransformData.visible; }

private:
    enum class HandleState : uint8_t
	{
    	Normal,
    	Hovered,
    	Pressed
	};

    void  UpdateTransform();
    bool  HitTestHandle(Tga::Vector2f aRefPos) const;
    bool  HitTestTrack(Tga::Vector2f aRefPos) const;
    float RefPosToValue(Tga::Vector2f aRefPos) const;
    void  ApplyHandleState() const;

    HandleState              myHandleState = HandleState::Normal;
    Tga::UISliderData        myData = {};
    Tga::UITransformData     myTransformData = {};
    Tga::Vector2f            myHitSize = {};
    Tga::Vector2f            myHandleHitSize = {};
    Tga::Vector2f            myRefRes = {};
    float                    myValue = 0.5f;
    bool                     myDragging = false;

    std::weak_ptr<UIImage_C> myTrackImage;
    std::weak_ptr<UIImage_C> myFillImage;
    std::weak_ptr<UIImage_C> myHandleImage;

    std::function<void(float)> myOnValueChanged;
};