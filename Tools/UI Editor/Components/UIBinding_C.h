#pragma once
#include <tge/components/Component.h>
#include <tge/scene/ScenePropertyTypes.h>

class UIImage_C;
class UIAnimator_C;

class UIBinding_C : public Component, public Utilities::EnableSharedFromThis<UIBinding_C>
{
public:
    UIBinding_C(){}
	~UIBinding_C() override {}
    void Setup(const Tga::UIBindingData& aData);
    void Update(float aDeltaTime) override;
    void TryFireTrigger(UIAnimator_C* aAnimator, Tga::UIAnimationTrigger aTrigger);
    void Register();
	void Unregister();

    void SetTargetValue(float aValue);
    float GetCurrentValue() const { return myCurrentValue; }
    UIFloatBindingType GetBindingType() const { return myData.floatBinding; }
private:
    void ApplyValue() const;
    Tga::UIBindingData myData = {};
    float myCurrentValue = 1.f;
    float myTargetValue = 1.f;
    bool myWasCriticalHigh = false;
	bool myWasHigh = false;
    bool myWasLow = false;
    bool myWasCriticalLow = false;
    bool myIsRegistered = false;
};