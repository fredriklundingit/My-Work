#include "stdafx.h"
#include "UIBinding_C.h"
#include "UIImage_C.h"
#include "UIAnimator_C.h"

void UIBinding_C::Setup(const Tga::UIBindingData& aData)
{
    myData = aData;
    myCurrentValue = 1.f;
    myTargetValue = 1.f;
}

void UIBinding_C::SetTargetValue(float aValue)
{
    myTargetValue = std::clamp(aValue, 0.f, 1.f);
}

void UIBinding_C::Update(float aDeltaTime)
{
    if (std::abs(myCurrentValue - myTargetValue) > 0.0001f)
    {
        myCurrentValue = std::lerp(myCurrentValue, myTargetValue, std::clamp(myData.lerpSpeed * aDeltaTime, 0.f, 1.f));
        ApplyValue();
    }

    if (!myIsRegistered)
    {
        return;
    }

    const bool isCriticalLow = myCurrentValue <= myData.criticalLowThreshold;
    const bool isLow = myCurrentValue <= myData.lowThreshold;
    const bool isHigh = myCurrentValue >= myData.highThreshold;
    const bool isCriticalHigh = myCurrentValue >= myData.criticalHighThreshold;

    if (auto animator = GetComponent<UIAnimator_C>())
    {
        const bool hadLow = myWasLow || myWasCriticalLow;
        const bool hadHigh = myWasHigh || myWasCriticalHigh;
        const bool hasLowClips = animator->HasClipForTrigger(Tga::UIAnimationTrigger::OnValueLow) || animator->HasClipForTrigger(Tga::UIAnimationTrigger::OnValueCriticalLow);
        const bool hasHighClips = animator->HasClipForTrigger(Tga::UIAnimationTrigger::OnValueHigh) || animator->HasClipForTrigger(Tga::UIAnimationTrigger::OnValueCriticalHigh);

        if (isCriticalLow && !myWasCriticalLow)
        {
            TryFireTrigger(animator.get(), Tga::UIAnimationTrigger::OnValueCriticalLow);
        }
        else if (isLow && !myWasLow)
        {
            TryFireTrigger(animator.get(), Tga::UIAnimationTrigger::OnValueLow);
        }
        else if (isCriticalHigh && !myWasCriticalHigh)
        {
            TryFireTrigger(animator.get(), Tga::UIAnimationTrigger::OnValueCriticalHigh);
        }
        else if (isHigh && !myWasHigh)
        {
            TryFireTrigger(animator.get(), Tga::UIAnimationTrigger::OnValueHigh);
        }
        else if (!isLow && hadLow && hasLowClips)
        {
            TryFireTrigger(animator.get(), Tga::UIAnimationTrigger::OnNormal);
        }
        else if (!isHigh && hadHigh && hasHighClips)
        {
            TryFireTrigger(animator.get(), Tga::UIAnimationTrigger::OnNormal);
        }
    }

    myWasCriticalLow = isCriticalLow;
    myWasLow = isLow;
    myWasHigh = isHigh;
    myWasCriticalHigh = isCriticalHigh;
}

void UIBinding_C::TryFireTrigger(UIAnimator_C* aAnimator, Tga::UIAnimationTrigger aTrigger)
{
    if (aAnimator->HasClipForTrigger(aTrigger))
    {
        aAnimator->FireTrigger(aTrigger);
    }
}

void UIBinding_C::Register()
{
    UIBindingManager::GetInstance().RegisterBinding(std::dynamic_pointer_cast<UIBinding_C>(shared_from_this()));
    myIsRegistered = true;
}

void UIBinding_C::Unregister()
{
    UIBindingManager::GetInstance().UnregisterBinding(std::dynamic_pointer_cast<UIBinding_C>(shared_from_this()));
    myIsRegistered = false;
}

void UIBinding_C::ApplyValue() const
{
    if (auto img = GetComponent<UIImage_C>())
    {
        auto param = img->GetShaderParam();
        param.x = myCurrentValue;
        img->SetShaderParam(param);
    }
}
