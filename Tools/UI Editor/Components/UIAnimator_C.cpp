#include "stdafx.h"
#include "UIAnimator_C.h"
#include "UIImage_C.h"
#include "UIText_C.h"
#include "UIButton_C.h"
#include "UIRelationship_C.h"

static float EvaluateEase(Tga::UIEaseType aType, float t)
{
    switch (aType)
    {
    case Tga::UIEaseType::Linear:
    {
        return t;
    }
    case Tga::UIEaseType::EaseInQuad:
    {
        return t * t;
    }
    case Tga::UIEaseType::EaseOutQuad:
    {
        return t * (2.f - t);
    }
    case Tga::UIEaseType::EaseInOutQuad:
    {
        return t < 0.5f ? 2.f * t * t : -1.f + (4.f - 2.f * t) * t;
    }
    case Tga::UIEaseType::EaseInCubic:
    {
        return t * t * t;
    }
    case Tga::UIEaseType::EaseOutCubic:
    {
        float f = t - 1.f;
        return f * f * f + 1.f;
    }
    case Tga::UIEaseType::EaseInOutCubic:
    {
        return t < 0.5f ? 4.f * t * t * t : (t - 1.f) * (2.f * t - 2.f) * (2.f * t - 2.f) + 1.f;
    }
    case Tga::UIEaseType::EaseOutBack:
    {
        constexpr float c1 = 1.70158f;
        constexpr float c3 = c1 + 1.f;
        const float f = t - 1.f;
        return 1.f + c3 * f * f * f + c1 * f * f;
    }
    case Tga::UIEaseType::EaseInElastic:
    {
        if (t <= 0.f)
        {
            return 0.f;
        }
        if (t >= 1.f)
        {
            return 1.f;
        }
        constexpr float c4 = (2.f * FMath::Pi) / 3.f;
        return -std::pow(2.f, 10.f * t - 10.f) * std::sin((t * 10.f - 10.75f) * c4);
    }
    case Tga::UIEaseType::EaseOutElastic:
    {
        if (t <= 0.f)
        {
            return 0.f;
        }
        if (t >= 1.f)
        {
            return 1.f;
        }
        constexpr float c4 = (2.f * FMath::Pi) / 3.f;
        return std::pow(2.f, -10.f * t) * std::sin((t * 10.f - 0.75f) * c4) + 1.f;
    }
    default:
    {
        return t;
    }
    }
}

void UIAnimator_C::RegisterAnimatable(Tga::UIAnimatable* aAnimatable)
{
    if (aAnimatable)
    {
        myAnimatables.push_back(aAnimatable);
    }
}

void UIAnimator_C::Setup(const Tga::UIAnimationData& aData)
{
    myData = aData;
}

void UIAnimator_C::Update(float aDeltaTime)
{
    if (!myIsPlaying)
    {
        return;
    }

    const Tga::UIAnimationClip* clip = GetClip(myCurrentClip);
    if (!clip)
    {
        return;
    }

    myCurrentTime += aDeltaTime;

    const float clipEnd = clip->keyframes.empty() ? 0.f : clip->keyframes.back().time;

    if (myCurrentTime >= clipEnd)
    {
        if (clip->loop)
        {
            myCurrentTime = 0.f;
        }
        else
        {
            myCurrentTime = clipEnd;
            myIsPlaying = false;
            ApplyFrame(EvaluateClip(*clip, myCurrentTime), clip);

            if (clip->trigger == Tga::UIAnimationTrigger::OnClick)
            {
                if (auto btn = GetComponent<UIButton_C>())
                {
                    btn->ReEvaluateState();
                }
            }
            return;
        }
    }

    ApplyFrame(EvaluateClip(*clip, myCurrentTime), clip);
}

void UIAnimator_C::Play(Tga::StringId aClipName)
{
    myCurrentClip = aClipName;
    myCurrentTime = 0.f;
    myIsPlaying = true;

    const Tga::UIAnimationClip* clip = GetClip(aClipName);
    myCurrentTrigger = clip ? clip->trigger : Tga::UIAnimationTrigger::None;

    if (!myAnimatables.empty())
    {
        auto* first = myAnimatables[0];
        myBlendFrom.position = first->GetPosition();
        myBlendFrom.size = first->GetSize();
        myBlendFrom.scale = first->GetScale();
        myBlendFrom.color = first->GetColor();
        myBlendFrom.rotation = first->GetRotation();
        myBlendFrom.valid = true;

        if (auto* img = dynamic_cast<UIImage_C*>(first))
        {
            myBlendFrom.shaderParam = img->GetShaderParam();
        }
    }
}

void UIAnimator_C::ScrubTo(Tga::StringId aClipName, float aTime, const AnimationFrame* aScrubStart)
{
    const Tga::UIAnimationClip* clip = GetClip(aClipName);
    if (!clip)
    {
        return;
    }

    AnimationFrame savedBlend = myBlendFrom;
    if (aScrubStart)
    {
        myBlendFrom = *aScrubStart;
    }
    else
    {
        myBlendFrom.valid = false;
    }

    ApplyFrame(EvaluateClip(*clip, aTime), clip);
    myBlendFrom = savedBlend;
}

void UIAnimator_C::FireTrigger(Tga::UIAnimationTrigger aTrigger)
{
    auto GetPriority = [](Tga::UIAnimationTrigger t) -> int
        {
            switch (t)
            {
            case Tga::UIAnimationTrigger::OnClick:
            case Tga::UIAnimationTrigger::OnPress: return 2;
            case Tga::UIAnimationTrigger::OnHover: return 1;
            default:                               return 0;
            }
        };

    const Tga::UIAnimationClip* target = nullptr;
    for (const auto& clip : myData.clips)
    {
        if (clip.trigger == aTrigger)
        {
            target = &clip;
            break;
        }
    }

    if (!target)
    {
        return;
    }

    if (myIsPlaying)
    {
        const Tga::UIAnimationClip* current = GetClip(myCurrentClip);
        if (current && !current->loop)
        {
            if (aTrigger != Tga::UIAnimationTrigger::OnNormal)
            {
                if (GetPriority(aTrigger) < GetPriority(myCurrentTrigger))
                {
                    return;
                }
            }
            else
            {
                if (GetPriority(myCurrentTrigger) >= 2)
                {
                    return;
                }
            }
        }
    }

    Play(target->name);
}

bool UIAnimator_C::HasClipForTrigger(Tga::UIAnimationTrigger aTrigger) const
{
    for (const auto& clip : myData.clips)
    {
        if (clip.trigger == aTrigger)
        {
            return true;
        }
    }

    return false;
}

Tga::UIAnimationClip* UIAnimator_C::GetClip(Tga::StringId aClipName)
{
    for (auto& clip : myData.clips)
    {
        if (clip.name == aClipName)
        {
            return &clip;
        }
    }
    return nullptr;
}

void UIAnimator_C::ApplyFrame(const AnimationFrame& aFrame,
    const Tga::UIAnimationClip* aClip)
{
    if (!aClip)
    {
        return;
    }

    if (aClip->animateSelf)
    {
        for (auto* animatable : myAnimatables)
        {
            ApplyFrameToAnimatable(animatable, aFrame, aClip);
        }
    }

    if (aClip->animateChildren)
    {
        if (auto rel = GetComponent<UIRelationship_C>())
        {
            for (auto& child : rel->GetChildren())
            {
                if (auto childAnim = child->GetComponent<UIAnimator_C>())
                {
                    for (auto* animatable : childAnim->GetAnimatables())
                    {
                        ApplyFrameToAnimatable(animatable, aFrame, aClip);
                    }
                }
            }
        }
    }
}

void UIAnimator_C::ApplyFrameToAnimatable(Tga::UIAnimatable* aTarget, const AnimationFrame& aFrame, const Tga::UIAnimationClip* aClip)
{
    if (!aTarget)
    {
        return;
    }

    if (aClip->animateColor)
    {
        aTarget->SetColor(aFrame.color);
    }

    if (aClip->animateSize)
    {
        aTarget->SetSize(aFrame.size);
    }

    if (aClip->animateScale)
    {
        aTarget->SetScale(aFrame.scale);
    }

    if (aClip->animatePosition)
    {
        if (aClip->relativePosition)
        {
            aTarget->SetPosition({
                aFrame.restPosition.x + aFrame.position.x,
                aFrame.restPosition.y + aFrame.position.y });
        }
        else
        {
            aTarget->SetPosition(aFrame.position);
        }
    }

    if (aClip->animateRotation)
    {
        if (aClip->relativeRotation)
        {
            aTarget->SetRotation(aFrame.restRotation + aFrame.rotation);
        }
        else
        {
            aTarget->SetRotation(aFrame.rotation);
        }
    }

    if (aClip->animateShaderParam)
    {
        if (auto* img = dynamic_cast<UIImage_C*>(aTarget))
        {
            img->SetShaderParam(aFrame.shaderParam);
        }
    }
}

UIAnimator_C::AnimationFrame UIAnimator_C::EvaluateClip(
    const Tga::UIAnimationClip& aClip, float aCurrentTime) const
{
    const auto& keys = aClip.keyframes;
    if (keys.empty())
    {
        return {};
    }

    const Tga::Vector2f restPos = myBlendFrom.valid ? myBlendFrom.position : Tga::Vector2f{ 0.f, 0.f };
    const float restRot = myBlendFrom.valid ? myBlendFrom.rotation : 0.f;

    auto stamp = [&](AnimationFrame& f)
        {
            f.restPosition = restPos;
            f.restRotation = restRot;
        };

    if (aCurrentTime <= keys.front().time)
    {
        if (myBlendFrom.valid && keys.front().time > 0.f)
        {
            float localT = aCurrentTime / keys.front().time;
            localT = EvaluateEase(keys.front().easeType, localT);
            AnimationFrame frame;
            float blendPosX = aClip.relativePosition ? 0.f : myBlendFrom.position.x;
            float blendPosY = aClip.relativePosition ? 0.f : myBlendFrom.position.y;
            frame.position.x = FMath::Lerp(blendPosX, keys.front().targetPosition.x, localT);
            frame.position.y = FMath::Lerp(blendPosY, keys.front().targetPosition.y, localT);
            float blendRot = aClip.relativeRotation ? 0.f : myBlendFrom.rotation;
            frame.rotation = FMath::Lerp(blendRot, keys.front().targetRotation, localT);
            frame.size.x = FMath::Lerp(myBlendFrom.size.x, keys.front().targetSize.x, localT);
            frame.size.y = FMath::Lerp(myBlendFrom.size.y, keys.front().targetSize.y, localT);
            frame.scale.x = FMath::Lerp(myBlendFrom.scale.x, keys.front().targetScale.x, localT);
            frame.scale.y = FMath::Lerp(myBlendFrom.scale.y, keys.front().targetScale.y, localT);
            frame.color.myR = FMath::Lerp(myBlendFrom.color.myR, keys.front().targetColor.myR, localT);
            frame.color.myG = FMath::Lerp(myBlendFrom.color.myG, keys.front().targetColor.myG, localT);
            frame.color.myB = FMath::Lerp(myBlendFrom.color.myB, keys.front().targetColor.myB, localT);
            frame.color.myA = FMath::Lerp(myBlendFrom.color.myA, keys.front().targetColor.myA, localT);
            frame.shaderParam.x = FMath::Lerp(myBlendFrom.shaderParam.x, keys.front().targetShaderParam.x, localT);
            frame.shaderParam.y = FMath::Lerp(myBlendFrom.shaderParam.y, keys.front().targetShaderParam.y, localT);
            frame.shaderParam.z = FMath::Lerp(myBlendFrom.shaderParam.z, keys.front().targetShaderParam.z, localT);
            frame.shaderParam.w = FMath::Lerp(myBlendFrom.shaderParam.w, keys.front().targetShaderParam.w, localT);
            stamp(frame);
            return frame;
        }
        AnimationFrame frame;
        frame.position = keys.front().targetPosition;
        frame.size = keys.front().targetSize;
        frame.scale = keys.front().targetScale;
        frame.color = keys.front().targetColor;
        frame.rotation = keys.front().targetRotation;
        frame.shaderParam = keys.front().targetShaderParam;
        stamp(frame);
        return frame;
    }

    if (aCurrentTime >= keys.back().time)
    {
        AnimationFrame frame;
        frame.position = keys.back().targetPosition;
        frame.size = keys.back().targetSize;
        frame.scale = keys.back().targetScale;
        frame.color = keys.back().targetColor;
        frame.rotation = keys.back().targetRotation;
        frame.shaderParam = keys.back().targetShaderParam;
        stamp(frame);
        return frame;
    }

    const Tga::UIKeyFrame* prev = nullptr;
    const Tga::UIKeyFrame* next = nullptr;
    for (int i = 0; i + 1 < (int)keys.size(); i++)
    {
        if (aCurrentTime >= keys[i].time && aCurrentTime < keys[i + 1].time)
        {
            prev = &keys[i];
            next = &keys[i + 1];
            break;
        }
    }
    if (!prev || !next)
    {
        return {};
    }

    float range = next->time - prev->time;
    float localT = EvaluateEase(next->easeType, (aCurrentTime - prev->time) / range);

    AnimationFrame frame;
    frame.position.x = FMath::Lerp(prev->targetPosition.x, next->targetPosition.x, localT);
    frame.position.y = FMath::Lerp(prev->targetPosition.y, next->targetPosition.y, localT);
    frame.size.x = FMath::Lerp(prev->targetSize.x, next->targetSize.x, localT);
    frame.size.y = FMath::Lerp(prev->targetSize.y, next->targetSize.y, localT);
    frame.scale.x = FMath::Lerp(prev->targetScale.x, next->targetScale.x, localT);
    frame.scale.y = FMath::Lerp(prev->targetScale.y, next->targetScale.y, localT);
    frame.color.myR = FMath::Lerp(prev->targetColor.myR, next->targetColor.myR, localT);
    frame.color.myG = FMath::Lerp(prev->targetColor.myG, next->targetColor.myG, localT);
    frame.color.myB = FMath::Lerp(prev->targetColor.myB, next->targetColor.myB, localT);
    frame.color.myA = FMath::Lerp(prev->targetColor.myA, next->targetColor.myA, localT);
    frame.rotation = FMath::Lerp(prev->targetRotation, next->targetRotation, localT);
    frame.shaderParam.x = FMath::Lerp(prev->targetShaderParam.x, next->targetShaderParam.x, localT);
    frame.shaderParam.y = FMath::Lerp(prev->targetShaderParam.y, next->targetShaderParam.y, localT);
    frame.shaderParam.z = FMath::Lerp(prev->targetShaderParam.z, next->targetShaderParam.z, localT);
    frame.shaderParam.w = FMath::Lerp(prev->targetShaderParam.w, next->targetShaderParam.w, localT);
    stamp(frame);
    return frame;
}