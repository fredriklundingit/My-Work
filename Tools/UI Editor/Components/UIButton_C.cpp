#include "stdafx.h"
#include "UIButton_C.h"
#include "UIAnimator_C.h"
#include "UIAudio_C.h"
#include "UIImage_C.h"
#include "tge/ui/UIUtilities.h"

void UIButton_C::Init()
{
    myImage = GetComponent<UIImage_C>();
    RegisterInput();
    ApplyState();
}

void UIButton_C::Setup(const Tga::UITransformData& aTransform, const Tga::UIButtonData& aButton, const Tga::Vector2f aRefRes)
{
    myData = aButton;
    myRefRes = aRefRes;
    mySize = aTransform.size;
    myPivot = aTransform.pivot;
    myState = aButton.interactable ? State::Normal : State::Disabled;
    myHitSize = (aButton.hitSize.x > 0.f && aButton.hitSize.y > 0.f) ? aButton.hitSize : aTransform.size;
}

void UIButton_C::ReEvaluateState() const
{
    if (const auto animator = GetComponent<UIAnimator_C>())
    {
        switch (myState)
        {
        case State::Hovered:
        {
            animator->FireTrigger(Tga::UIAnimationTrigger::OnHover);
            break;
        }
        default:
        {
            animator->FireTrigger(Tga::UIAnimationTrigger::OnNormal);
            break;
        }
        }
    }
}

void UIButton_C::Update([[maybe_unused]] float aDeltaTime)
{
}

bool UIButton_C::HitTest(const Tga::Vector2f aRefSpaceMousePos) const
{
    const float rotRad = NCE::GetUIWorldRotationRad(myGameObject);
    return NCE::HitTestRotatedBox(aRefSpaceMousePos, GetCenter(), myHitSize * 0.5f, rotRad);
}

void UIButton_C::SetState(const State aState)
{
    if (myState == aState)
    {
        return;
    }

    myState = aState;
    ApplyState();

    if (const auto animator = GetComponent<UIAnimator_C>())
    {
        switch (aState)
        {
        case State::Normal:
        {
            animator->FireTrigger(Tga::UIAnimationTrigger::OnNormal);
            break;
        }
        case State::Hovered:
        {
            animator->FireTrigger(Tga::UIAnimationTrigger::OnHover);
            break;
        }
        case State::Pressed:
        {
            animator->FireTrigger(Tga::UIAnimationTrigger::OnPress);
            break;
        }
        default:
            break;
        }
    }
}

void UIButton_C::ApplyState() const
{
    const auto img = myImage.lock();
    if (!img)
    {
        return;
    }

    // Texture — always owned by button state
    switch (myState)
    {
    case State::Normal:
    {
        img->SetTexture(myData.normalTexture);
        break;
    }
    case State::Hovered:
    {
        img->SetTexture(myData.hoveredTexture.IsEmpty() ? myData.normalTexture : myData.hoveredTexture);
        break;
    }
    case State::Pressed:
    {
        img->SetTexture(myData.pressedTexture.IsEmpty() ? myData.normalTexture : myData.pressedTexture);
        break;
    }
    case State::Disabled:
    {
        img->SetTexture(myData.disabledTexture.IsEmpty() ? myData.normalTexture : myData.disabledTexture);
        break;
    }
    default:
        break;
    }

    // Color — only applied when animator is not playing
    const auto animator = GetComponent<UIAnimator_C>();
    if (animator && animator->IsPlaying())
    {
        return;
    }

    switch (myState)
    {
    case State::Normal:
    {
        img->SetColor(myData.normalColor);
        break;
    }
    case State::Hovered:
    {
        img->SetColor(myData.hoveredColor);
        break;
    }
    case State::Pressed:
    {
        img->SetColor(myData.pressedColor);
        break;
    }
    case State::Disabled:
    {
        img->SetColor(myData.disabledColor);
        break;
    }
    default:
        break;
    }
}

void UIButton_C::ReceiveInput(const InputEvent anEvent, const std::any& someData)
{
    if (myState == State::Disabled)
    {
        return;
    }

    const auto [mouseScreenPos, screenSize] = std::any_cast<UIMouseEvent>(someData);
    const Tga::Vector2f refPos = NCE::ScreenToRefSpace(mouseScreenPos, myRefRes, screenSize);

    if (anEvent == InputEvent::Hover)
    {
        const bool wasHovered = (myState == State::Hovered);
        if (HitTest(refPos))
        {
            if (myState != State::Pressed)
            {
                SetState(State::Hovered);
                if (!wasHovered)
                {
                    if (const auto audio = GetComponent<UIAudio_C>())
                    {
                        audio->Play(UIAudioEvent::OnHover);
                    }
                }
            }
        }
        else
        {
            if (myState != State::Pressed)
            {
                SetState(State::Normal);
            }
        }
    }
    else if (anEvent == InputEvent::MenuLClick)
    {
        if (HitTest(refPos))
        {
            SetState(State::Pressed);
        }
    }
    else if (anEvent == InputEvent::MenuLRelease)
    {
        if (myState == State::Pressed)
        {
            const bool stillOver = HitTest(refPos);
            if (stillOver && myOnClick)
            {
                if (const auto audio = GetComponent<UIAudio_C>())
                {
                    audio->Play(UIAudioEvent::OnClick);
                }
                myOnClick();
            }

            if (const auto animator = GetComponent<UIAnimator_C>())
            {
                if (stillOver)
                {
                    animator->FireTrigger(Tga::UIAnimationTrigger::OnClick);
                }
            }

            SetState(stillOver ? State::Hovered : State::Normal);
        }
    }
}

void UIButton_C::RegisterInput()
{
    RegisterToMapper({ InputEvent::Hover,
                       InputEvent::MenuLClick,
                       InputEvent::MenuLRelease });
}

void UIButton_C::UnregisterInput()
{
    UnRegisterToMapper({ InputEvent::Hover,
                         InputEvent::MenuLClick,
                         InputEvent::MenuLRelease });
}

Tga::Vector2f UIButton_C::GetCenter() const
{
    const float rotRad = NCE::GetUIWorldRotationRad(myGameObject);
    return NCE::ComputeUICenter(NCE::GetUIWorldPosition(myGameObject), mySize, myPivot, rotRad);
}

Tga::Vector2f UIButton_C::GetSize() const
{
    return mySize;
}

Tga::Vector2f UIButton_C::GetHitSize() const
{
    return myHitSize;
}