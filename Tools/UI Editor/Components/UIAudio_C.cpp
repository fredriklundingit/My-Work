#include "stdafx.h"
#include "UIAudio_C.h"

#include "../../../../Game/source/Audio/AudioManager.h"

void UIAudio_C::Play(UIAudioEvent aEvent)
{
    if (aEvent == UIAudioEvent::OnSliderChanged)
    {
        if (mySliderCooldown > 0.f)
        {
            return;
        }
            
        mySliderCooldown = mySliderInterval;
    }

    const Tga::StringId* sound = nullptr;
    switch (aEvent)
    {
    case UIAudioEvent::OnHover:         sound = &myData.hoverEvent;     break;
    case UIAudioEvent::OnClick:         sound = &myData.clickEvent;     break;
    case UIAudioEvent::OnSliderChanged: sound = &myData.sliderEvent;    break;
    case UIAudioEvent::OnToggleOn:      sound = &myData.toggleOnEvent;  break;
    case UIAudioEvent::OnToggleOff:     sound = &myData.toggleOffEvent; break;
    default: return;
    }

    if (sound && !sound->IsEmpty())
    {
        AudioManager::GetInstance()->PlayNonSpatialisedAudio(sound->GetString());
    }
}

void UIAudio_C::Update(float aDeltaTime)
{
    if (mySliderCooldown > 0.f)
    {
        mySliderCooldown -= aDeltaTime;
    }
}
