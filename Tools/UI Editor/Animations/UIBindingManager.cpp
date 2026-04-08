#include "stdafx.h"
#include "UIBindingManager.h"

#include "../../../Game/source/Audio/AudioManager.h"
#include "tge/components/UI/UIBinding_C.h"

#include <tge/engine.h>

UIBindingManager& UIBindingManager::GetInstance()
{
    static UIBindingManager instance;
    return instance;
}

void UIBindingManager::SetFloat(UIFloatBindingType aType, const float aValue)
{
    switch (aType)
    {
    case UIFloatBindingType::VolumeMaster:
        AudioManager::GetInstance()->SetMasterVolume(aValue);
        break;
    case UIFloatBindingType::VolumeSFX:
        AudioManager::GetInstance()->SetSFXVolume(aValue);
        break;
    case UIFloatBindingType::VolumeMusic:
        AudioManager::GetInstance()->SetMusicVolume(aValue);
        break;
    case UIFloatBindingType::VolumeAmbience:
        AudioManager::GetInstance()->SetAmbienceVolume(aValue);
        break;
    case UIFloatBindingType::PlayerHealthNormalized:
    case UIFloatBindingType::PlayerAmmoNormalized:
    case UIFloatBindingType::BatteryPower:
        myFloatValues[static_cast<size_t>(aType)] = aValue;
        for (const auto& binding : myBindings)
        {
            if (binding->GetBindingType() == aType)
            {
                binding->SetTargetValue(aValue);
            }
        }
        break;
    default:
        break;
    }
}

float UIBindingManager::GetFloat(UIFloatBindingType aType) const
{
    switch (aType)
    {
    case UIFloatBindingType::VolumeMaster:
        return AudioManager::GetInstance()->GetVolume(AudioBusType::Master);
    case UIFloatBindingType::VolumeSFX:
        return AudioManager::GetInstance()->GetVolume(AudioBusType::SFX);
    case UIFloatBindingType::VolumeMusic:
        return AudioManager::GetInstance()->GetVolume(AudioBusType::Music);
    case UIFloatBindingType::VolumeAmbience:
        return AudioManager::GetInstance()->GetVolume(AudioBusType::Ambience);
    case UIFloatBindingType::PlayerHealthNormalized:
    case UIFloatBindingType::PlayerAmmoNormalized:
    case UIFloatBindingType::BatteryPower:
        return myFloatValues[static_cast<size_t>(aType)];
    default:
        return 0.f;
    }
}

void UIBindingManager::SetBool(const UIBoolBindingType aType, const bool aValue)
{
    switch (aType)
    {
    case UIBoolBindingType::FullScreen:
        Tga::Engine::GetInstance()->SetFullScreen(aValue);
        break;
    default:
        break;
    }
}

bool UIBindingManager::GetBool(const UIBoolBindingType aType)
{
    switch (aType)
    {
    case UIBoolBindingType::FullScreen:
        return Tga::Engine::GetInstance()->IsFullScreen();
    default:
        return false;
    }
}

void UIBindingManager::RegisterBinding(std::shared_ptr<UIBinding_C> aBinding)
{
    const float current = GetFloat(aBinding->GetBindingType());
    aBinding->SetTargetValue(current);
    myBindings.emplace_back(std::move(aBinding));
}

void UIBindingManager::UnregisterBinding(const std::shared_ptr<UIBinding_C>& aBinding)
{
    auto it = std::ranges::find(myBindings, aBinding);
    if (it != myBindings.end())
    {
        myBindings.erase(it);
    }
}