#pragma once
#include <tge/components/Component.h>
#include <tge/scene/ScenePropertyTypes.h>
#include <tge/ui/UIAnimatable.h>
#include <vector>

class UIAnimator_C : public Component
{
public:
    struct AnimationFrame
    {
        Tga::Vector4f shaderParam = { 0.f, 0.f, 0.f, 0.f };
        Tga::Vector2f position = { 0.f, 0.f };
        Tga::Vector2f size = { 100.f, 100.f };
        Tga::Vector2f scale = { 1.f, 1.f };
        Tga::Color    color = { 1.f, 1.f, 1.f, 1.f };
        float         rotation = 0.f;
        bool          valid = false;
        Tga::Vector2f restPosition = { 0.f, 0.f };
        float         restRotation = 0.f;
    };

    void Setup(const Tga::UIAnimationData& aData);
    void Update(float aDeltaTime) override;
    void Play(Tga::StringId aClipName);
    void ScrubTo(Tga::StringId aClipName, float aTime, const AnimationFrame* aScrubStart);
    void FireTrigger(Tga::UIAnimationTrigger aTrigger);
    bool HasClipForTrigger(Tga::UIAnimationTrigger aTrigger) const;
    void RegisterAnimatable(Tga::UIAnimatable* aAnimatable);
    bool IsPlaying() const { return myIsPlaying; }

    const std::vector<Tga::UIAnimatable*>& GetAnimatables() const { return myAnimatables; }

private:
    Tga::UIAnimationClip* GetClip(Tga::StringId aClipName);
    AnimationFrame        EvaluateClip(const Tga::UIAnimationClip& aClip, float aTime) const;
    void                  ApplyFrame(const AnimationFrame& aFrame, const Tga::UIAnimationClip* aClip);
    void                  ApplyFrameToAnimatable(Tga::UIAnimatable* aTarget, const AnimationFrame& aFrame, const Tga::UIAnimationClip* aClip);

    std::vector<Tga::UIAnimatable*> myAnimatables;
    AnimationFrame                  myBlendFrom;
    Tga::UIAnimationData            myData;
    Tga::StringId                   myCurrentClip;
    Tga::UIAnimationTrigger         myCurrentTrigger = Tga::UIAnimationTrigger::None;
    float                           myCurrentTime = 0.f;
    bool                            myIsPlaying = false;
};