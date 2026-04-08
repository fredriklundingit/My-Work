#pragma once
#include <tge/components/Component.h>
#include <tge/scene/ScenePropertyTypes.h>

enum class UIAudioEvent : uint8_t
{
    OnHover,
    OnClick,
    OnSliderChanged,
    OnToggleOn,
    OnToggleOff
};

class UIAudio_C : public Component
{
public:
    void Setup(const Tga::UIAudioData& aData) { myData = aData; }
    void Play(UIAudioEvent aEvent);
    void Update(float aDeltaTime) override;
    void SetSliderSoundInterval(float aSeconds) { mySliderInterval = aSeconds; }
private:
    Tga::UIAudioData myData = {};
    float mySliderCooldown = 0.f;
    float mySliderInterval = 0.2f;
};