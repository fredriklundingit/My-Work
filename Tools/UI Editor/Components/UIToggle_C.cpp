#include "stdafx.h"
#include "UIToggle_C.h"
#include "UIImage_C.h"
#include "UIAudio_C.h"
#include "tge/ui/UIUtilities.h"

void UIToggle_C::Init()
{
    RegisterInput();
}

void UIToggle_C::SetImages(const std::shared_ptr<UIImage_C>& aBackground, const std::shared_ptr<UIImage_C>& aCheckmark)
{
    myBackgroundImage = aBackground;
    myCheckmarkImage = aCheckmark;
}

void UIToggle_C::Setup(const Tga::UITransformData& aTransform, const Tga::UIToggleData& aToggle, const Tga::Vector2f aRefRes)
{
    myData = aToggle;
    myTransformData = aTransform;
    myRefRes = aRefRes;

    myHitSize = (aToggle.hitSize.x > 0.f && aToggle.hitSize.y > 0.f) ? aToggle.hitSize : aTransform.size;
    myCheckmarkSize = (aToggle.checkmarkSize.x > 0.f && aToggle.checkmarkSize.y > 0.f) ? aToggle.checkmarkSize : aTransform.size;

    if (aToggle.boolBinding != UIBoolBindingType::None)
    {
        myValue = UIBindingManager::GetInstance().GetBool(aToggle.boolBinding);
    }
    else
    {
        myValue = aToggle.defaultValue;
    }
}

void UIToggle_C::SetValue(const bool aValue)
{
    if (myValue == aValue)
    {
        return;
    }

    myValue = aValue;

    if (myData.boolBinding != UIBoolBindingType::None)
    {
        UIBindingManager::GetInstance().SetBool(myData.boolBinding, myValue);
    }

    if (myOnValueChanged)
    {
        myOnValueChanged(myValue);
    }

    ApplyState();
}

void UIToggle_C::Update([[maybe_unused]] float aDeltaTime)
{
    UpdateTransform();
}

void UIToggle_C::UpdateTransform() const
{
    const auto background = myBackgroundImage.lock();
    const auto checkmark = myCheckmarkImage.lock();

    if (!background || !checkmark)
    {
        return;
    }

    if (!myTransformData.visible)
    {
        background->SetVisible(false);
        checkmark->SetVisible(false);
        return;
    }

    background->SetVisible(true);
    checkmark->SetVisible(true);

    const Tga::Vector2f center = GetCenter();

    background->SetPositionOverride(center);
    background->SetSize(myTransformData.size);

    checkmark->SetPositionOverride(center);
    checkmark->SetSize(myCheckmarkSize);

    ApplyState();
}

void UIToggle_C::ApplyState() const
{
    const auto background = myBackgroundImage.lock();
    const auto checkmark = myCheckmarkImage.lock();

    if (!background || !checkmark)
    {
        return;
    }

    if (myValue)
    {
        background->SetColor(myData.backgroundOnColor);
    }
    else
    {
        background->SetColor(myData.backgroundOffColor);
    }

    if (myValue)
    {
        const Tga::StringId bgTexture = myData.backgroundOnTexture.IsEmpty() ? myData.backgroundOffTexture : myData.backgroundOnTexture;
        background->SetTexture(bgTexture);
    }
    else
    {
        background->SetTexture(myData.backgroundOffTexture);
    }

    if (myValue)
    {
        checkmark->SetColor(myData.checkmarkColor);
    }
    else
    {
        checkmark->SetColor(Tga::Color{ 0.f, 0.f, 0.f, 0.f });
    }
}

Tga::Vector2f UIToggle_C::GetCenter() const
{
    const float rotRad = NCE::GetUIWorldRotationRad(myGameObject);
    return NCE::ComputeUICenter(NCE::GetUIWorldPosition(myGameObject), myTransformData.size, myTransformData.pivot, rotRad);
}

void UIToggle_C::ReceiveInput(const InputEvent anEvent, const std::any& someData)
{
    if (!myData.interactable)
    {
        return;
    }

    const auto [mouseScreenPos, screenSize] = std::any_cast<UIMouseEvent>(someData);
    const Tga::Vector2f refPos = NCE::ScreenToRefSpace(mouseScreenPos, myRefRes, screenSize);
    const float rotRad = NCE::GetUIWorldRotationRad(myGameObject);
    const bool hit = NCE::HitTestRotatedBox(refPos, GetCenter(), myHitSize * 0.5f, rotRad);

    if (anEvent == InputEvent::MenuLClick)
    {
        if (hit)
        {
            const bool newValue = !myValue;
            SetValue(newValue);

            if (const auto audio = GetComponent<UIAudio_C>())
            {
                if (newValue)
                {
                    audio->Play(UIAudioEvent::OnToggleOn);
                }
                else
                {
                    audio->Play(UIAudioEvent::OnToggleOff);
                }
            }
        }
    }
}

void UIToggle_C::RegisterInput()
{
    RegisterToMapper({ InputEvent::Hover, InputEvent::MenuLClick });
}

void UIToggle_C::UnregisterInput()
{
    UnRegisterToMapper({ InputEvent::Hover, InputEvent::MenuLClick });
}