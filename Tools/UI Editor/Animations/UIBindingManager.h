#pragma once

class UIBinding_C;

enum class UIFloatBindingType : uint8_t
{
    None,
    VolumeMaster,
    VolumeSFX,
    VolumeMusic,
    VolumeAmbience,
    PlayerHealthNormalized,
    PlayerAmmoNormalized,
    BatteryPower,
    Count
};

enum class UIBoolBindingType : uint8_t
{
    None,
    FullScreen,
    Count
};

class UIBindingManager
{
public:
    static UIBindingManager& GetInstance();

    void   SetFloat(UIFloatBindingType aType, float aValue);
    float  GetFloat(UIFloatBindingType aType) const;

    static void   SetBool(UIBoolBindingType aType, bool aValue);
    static bool   GetBool(UIBoolBindingType aType);

    void RegisterBinding(std::shared_ptr<UIBinding_C> aBinding);
    void UnregisterBinding(const std::shared_ptr<UIBinding_C>& aBinding);

private:
    std::vector<std::shared_ptr<UIBinding_C>> myBindings;
    std::array<float, static_cast<size_t>(UIFloatBindingType::Count)> myFloatValues = {};
};