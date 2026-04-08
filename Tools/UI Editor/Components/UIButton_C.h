#pragma once
#include "tge/ui/UIUtilities.h"
#include <tge/components/Component.h>
#include <tge/scene/ScenePropertyTypes.h>
#include <functional>

class UIImage_C;

class UIButton_C : public Component, public InputObserver
{
public:
    UIButton_C() = default;
    ~UIButton_C() override = default;

    void Init() override;
    void Update(float aDeltaTime) override;
    void Setup(const Tga::UITransformData& aTransform, const Tga::UIButtonData& aButton, Tga::Vector2f aRefRes);
    void ReEvaluateState() const;
    void ReceiveInput(InputEvent anEvent, const std::any& someData) override;
    void RegisterInput() override;
    void UnregisterInput() override;

    void SetOnClick(const std::function<void()>& aCallback) { myOnClick = aCallback; }
    void SetVisible(const bool aVisible) { myVisible = aVisible; }

    Tga::Vector2f GetCenter()   const;
    Tga::Vector2f GetSize()     const;
    Tga::Vector2f GetHitSize()  const;
    float         GetRotation() const { return NCE::GetUIWorldRotationRad(myGameObject); }
    bool          IsVisible()   const { return myVisible; }

private:
    enum class State { Normal, Hovered, Pressed, Disabled };

    bool HitTest(Tga::Vector2f aRefSpaceMousePos) const;
    void SetState(State aState);
    void ApplyState() const;

    Tga::UIButtonData        myData = {};
    Tga::Vector2f            myPivot = {};
    Tga::Vector2f            mySize = {};
    Tga::Vector2f            myHitSize = {};
    Tga::Vector2f            myRefRes = {};
    State                    myState = State::Normal;
    bool                     myVisible = true;

    std::weak_ptr<UIImage_C>   myImage;
    std::function<void()>      myOnClick;
};