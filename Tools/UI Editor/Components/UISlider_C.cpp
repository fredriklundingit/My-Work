#include "stdafx.h"
#include "UISlider_C.h"
#include "UIImage_C.h"
#include "UIAudio_C.h"

void UISlider_C::Init()
{
    RegisterInput();
}

void UISlider_C::SetImages(const std::shared_ptr<UIImage_C>& aTrack, const std::shared_ptr<UIImage_C>& aFill, const std::shared_ptr<UIImage_C>& aHandle)
{
    myTrackImage = aTrack;
    myFillImage = aFill;
    myHandleImage = aHandle;
}

void UISlider_C::Setup(const Tga::UITransformData& aTransform, const Tga::UISliderData& aSlider, const Tga::Vector2f aRefRes)
{
    myData = aSlider;
    myTransformData = aTransform;
    myRefRes = aRefRes;

    myHitSize = (aSlider.hitSize.x > 0.f && aSlider.hitSize.y > 0.f) ? aSlider.hitSize : aTransform.size;
    myHandleHitSize = (aSlider.handleHitSize.x > 0.f && aSlider.handleHitSize.y > 0.f) ? aSlider.handleHitSize : aSlider.handleSize;

    if (aSlider.floatBinding != UIFloatBindingType::None)
    {
        myValue = UIBindingManager::GetInstance().GetFloat(aSlider.floatBinding);
    }
    else
    {
        myValue = aSlider.defaultValue;
    }
}

void UISlider_C::SetValue(const float aValue)
{
    const float clamped = std::clamp(aValue, myData.minValue, myData.maxValue);
    if (std::abs(clamped - myValue) < 0.0001f)
    {
        return;
    }

    myValue = clamped;

    if (myData.floatBinding != UIFloatBindingType::None)
    {
        UIBindingManager::GetInstance().SetFloat(myData.floatBinding, myValue);
    }

    if (myOnValueChanged)
    {
        myOnValueChanged(myValue);
    }

    if (auto audio = GetComponent<UIAudio_C>())
    {
        audio->Play(UIAudioEvent::OnSliderChanged);
    }
}

void UISlider_C::Update([[maybe_unused]] float aDeltaTime)
{
    UpdateTransform();
}

void UISlider_C::UpdateTransform()
{
    const auto track = myTrackImage.lock();
    const auto fill = myFillImage.lock();
    const auto handle = myHandleImage.lock();

    if (!track || !fill || !handle)
    {
        return;
    }

    if (!myTransformData.visible)
    {
        track->SetVisible(false);
        fill->SetVisible(false);
        handle->SetVisible(false);
        return;
    }

    track->SetVisible(true);
    fill->SetVisible(true);
    handle->SetVisible(true);

    const float worldRotRad = NCE::GetUIWorldRotationRad(myGameObject);
    const float t = (myData.maxValue - myData.minValue) > 0.f ? (myValue - myData.minValue) / (myData.maxValue - myData.minValue) : 0.f;
    const Tga::Vector2f center = GetCenter();

    // Track
    track->SetPositionOverride(center);
    track->SetSize(myTransformData.size);
    track->SetColor(myData.trackColor);

    // Fill
    const float fillWidth = myTransformData.size.x * t;
    const float fillLocalX = -myTransformData.size.x * 0.5f + fillWidth * 0.5f;
    const Tga::Vector2f fillCenter = NCE::RotateOffset(center, { fillLocalX, 0.f }, worldRotRad);
    fill->SetPositionOverride(fillCenter);
    fill->SetSize({ std::max(fillWidth, 0.001f), myTransformData.size.y });
    fill->SetColor(myData.fillColor);

    // Handle
    handle->SetPositionOverride(GetHandleCenter());
    handle->SetSize(myData.handleSize);
    ApplyHandleState();
}

Tga::Vector2f UISlider_C::GetCenter() const
{
    const float rotRad = NCE::GetUIWorldRotationRad(myGameObject);
    return NCE::ComputeUICenter(NCE::GetUIWorldPosition(myGameObject), myTransformData.size, myTransformData.pivot, rotRad);
}

Tga::Vector2f UISlider_C::GetHandleCenter() const
{
    const float t = (myData.maxValue - myData.minValue) > 0.f ? (myValue - myData.minValue) / (myData.maxValue - myData.minValue) : 0.f;
    const float rotRad = NCE::GetUIWorldRotationRad(myGameObject);
    const float handleLocalX = -myTransformData.size.x * 0.5f + myTransformData.size.x * t;
    return NCE::RotateOffset(GetCenter(), { handleLocalX, 0.f }, rotRad);
}

bool UISlider_C::HitTestTrack(const Tga::Vector2f aRefPos) const
{
    const float rotRad = NCE::GetUIWorldRotationRad(myGameObject);
    return NCE::HitTestRotatedBox(aRefPos, GetCenter(), myHitSize * 0.5f, rotRad);
}

bool UISlider_C::HitTestHandle(const Tga::Vector2f aRefPos) const
{
    const float rotRad = NCE::GetUIWorldRotationRad(myGameObject);
    return NCE::HitTestRotatedBox(aRefPos, GetHandleCenter(), myHandleHitSize * 0.5f, rotRad);
}

float UISlider_C::RefPosToValue(const Tga::Vector2f aRefPos) const
{
    const float rotRad = NCE::GetUIWorldRotationRad(myGameObject);
    const Tga::Vector2f local = NCE::WorldToLocal(aRefPos, GetCenter(), rotRad);
    const float t = std::clamp((local.x + myTransformData.size.x * 0.5f) / myTransformData.size.x, 0.f, 1.f);
    return myData.minValue + t * (myData.maxValue - myData.minValue);
}

void UISlider_C::ApplyHandleState() const
{
    auto handle = myHandleImage.lock();
    if (!handle)
    {
        return;
    }

    switch (myHandleState)
    {
    case HandleState::Normal:
    {
        handle->SetColor(myData.handleColor);
        handle->SetTexture(myData.handleTexture);
        break;
    }
    case HandleState::Hovered:
    {
        handle->SetColor(myData.handleHoveredColor);
        handle->SetTexture(myData.handleHoveredTexture.IsEmpty() ? myData.handleTexture : myData.handleHoveredTexture);
        break;
    }
    case HandleState::Pressed:
    {
        handle->SetColor(myData.handlePressedColor);
        handle->SetTexture(myData.handlePressedTexture.IsEmpty() ? myData.handleTexture : myData.handlePressedTexture);
        break;
    }
    default:
        break;
    }
}

void UISlider_C::ReceiveInput(const InputEvent anEvent, const std::any& someData)
{
    if (!myData.interactable)
    {
        return;
    }

    auto [mouseScreenPos, screenSize] = std::any_cast<UIMouseEvent>(someData);
    const Tga::Vector2f refPos = NCE::ScreenToRefSpace(mouseScreenPos, myRefRes, screenSize);

    if (anEvent == InputEvent::Hover)
    {
        if (!myDragging)
        {
            if (HitTestHandle(refPos))
            {
                myHandleState = HandleState::Hovered;
            }
            else
            {
                myHandleState = HandleState::Normal;
            }
            ApplyHandleState();
        }
    }
    else if (anEvent == InputEvent::MenuLClick)
    {
        if (HitTestHandle(refPos))
        {
            myDragging = true;
            myHandleState = HandleState::Pressed;
            ApplyHandleState();
        }
        else if (HitTestTrack(refPos))
        {
            SetValue(RefPosToValue(refPos));
            myDragging = true;
            myHandleState = HandleState::Pressed;
            ApplyHandleState();
        }
    }
    else if (anEvent == InputEvent::MenuLHeld)
    {
        if (myDragging)
        {
            SetValue(RefPosToValue(refPos));
        }
    }
    else if (anEvent == InputEvent::MenuLRelease)
    {
        myDragging = false;
        if (HitTestHandle(refPos))
        {
            myHandleState = HandleState::Hovered;
        }
        else
        {
            myHandleState = HandleState::Normal;
        }
        ApplyHandleState();
    }
}

void UISlider_C::RegisterInput()
{
    RegisterToMapper({ InputEvent::Hover, InputEvent::MenuLClick,
                       InputEvent::MenuLHeld, InputEvent::MenuLRelease });
}

void UISlider_C::UnregisterInput()
{
    UnRegisterToMapper({ InputEvent::Hover, InputEvent::MenuLClick,
                         InputEvent::MenuLHeld, InputEvent::MenuLRelease });
}