#include "stdafx.h"
#include "UIAnimationEditor.h"

#include <imgui.h>
#include "../../../Game/source/SceneManagement/UIScene.h"
#include "../../../Game/source/Objects/GameObject.h"
#include <tge/components/UI/UIAnimator_C.h>
#include <tge/stringRegistry/StringRegistry.h>
#include <tge/components/UI/UIImage_C.h>
#include <Scene/ActiveScene.h>
#include <Editor.h>
#include <magic_enum/magic_enum.hpp>
#include <tge/editor/CommandManager/CommandManager.h>
#include <Tools/SceneObjectProperties/ChangePropertyOverridesCommand.h>
#include <tge/scene/ScenePropertyTypes.h>

using namespace Tga;

Tga::UIAnimationClip* UIAnimationEditor::GetWorkingClip()
{
    if (mySelectedClip.IsEmpty())
    {
        return nullptr;
    }
    for (auto& clip : myWorkingAnimData.clips)
    {
        if (clip.name == mySelectedClip)
        {
            return &clip;
        }
    }
    return nullptr;
}

//
// Open / Close / Save
//

void UIAnimationEditor::OpenForObject(const uint32_t aSceneObjectId, UIScene* aLiveScene)
{
    mySceneObjectId = aSceneObjectId;
    myLiveScene = aLiveScene;
    myIsOpen = true;
    mySelectedClip = {};
    myCurrentTime = 0.f;
    myScrubTime = 0.f;
    myHasValidProperty = false;
    myWorkingAnimData = {};

    // Snapshot
    // Records the live object staate at open time. Only used by RestoreSnapshot
    // on close-without-save. Never modified after this point.
    mySnapshot = {};
    if (myLiveScene)
    {
        auto it = myLiveScene->GetGameObjectMap().find(mySceneObjectId);
        if (it != myLiveScene->GetGameObjectMap().end())
        {
            if (auto anim = it->second->GetComponent<UIAnimator_C>())
            {
                if (!anim->GetAnimatables().empty())
                {
                    auto* first = anim->GetAnimatables()[0];
                    mySnapshot.position = first->GetPosition();
                    mySnapshot.size = first->GetSize();
                    mySnapshot.scale = first->GetScale();
                    mySnapshot.color = first->GetColor();
                    mySnapshot.rotation = first->GetRotation();
                    mySnapshot.valid = true;
                }
            }
        }
    }

    Tga::Scene* scene = GetActiveScene();
    if (scene)
    {
        Tga::SceneObject* sceneObject = scene->GetSceneObject(mySceneObjectId);
        if (sceneObject)
        {
            mySnapshot.sceneObjectPosition = sceneObject->GetPosition();
            mySnapshot.sceneObjectRotation = sceneObject->GetEuler();
            mySnapshot.sceneObjectScale = sceneObject->GetScale();
        }
    }

    // Read animation data once into working copy
    // Also cache the source/override property pair for Save().
    if (scene)
    {
        Tga::SceneObject* sceneObject = scene->GetSceneObject(mySceneObjectId);
        if (sceneObject)
        {
            Tga::SceneObjectDefinitionManager& defManager = Tga::Editor::GetEditor()->GetSceneObjectDefinitionManager();

            std::vector<Tga::SceneObject::PropertySourceAndOveride> allProperties;
            sceneObject->CalculateEditablePropertySet(defManager, allProperties);

            for (const auto& pso : allProperties)
            {
                if (pso.source.type != Tga::GetPropertyType<Tga::CopyOnWriteWrapper<Tga::UIAnimationData>>())
                {
                    continue;
                }

                mySourceProperty = pso.source;
                myOverrideProperty = pso.override;
                myHasValidProperty = true;

                // Use override value if present, otherwise source value
                Tga::SceneProperty resolved = pso.source;
                if (pso.override.name == pso.source.name)
                {
                    resolved.value = pso.override.value;
                }

                myWorkingAnimData = resolved.value.Get<Tga::CopyOnWriteWrapper<Tga::UIAnimationData>>()->Get();

                break;
            }
        }
    }

    // Rest position
    myRestPosition = mySnapshot.position;
    myRestRotation = mySnapshot.rotation;
}

void UIAnimationEditor::RestoreSnapshot()
{
    if (!mySnapshot.valid || !myLiveScene)
    {
        return;
    }

    auto it = myLiveScene->GetGameObjectMap().find(mySceneObjectId);
    if (it == myLiveScene->GetGameObjectMap().end())
    {
        return;
    }

    if (auto anim = it->second->GetComponent<UIAnimator_C>())
    {
        for (auto* animatable : anim->GetAnimatables())
        {
            animatable->SetPosition(mySnapshot.position);
            animatable->SetSize(mySnapshot.size);
            animatable->SetScale(mySnapshot.scale);
            animatable->SetColor(mySnapshot.color);
            animatable->SetRotation(mySnapshot.rotation);
        }
    }

    Tga::Scene* scene = GetActiveScene();
    if (scene)
    {
        Tga::SceneObject* sceneObject = scene->GetSceneObject(mySceneObjectId);
        if (sceneObject)
        {
            sceneObject->GetPosition() = mySnapshot.sceneObjectPosition;
            sceneObject->GetEuler() = mySnapshot.sceneObjectRotation;
            sceneObject->GetScale() = mySnapshot.sceneObjectScale;
        }
    }

    mySnapshot.valid = false;
}

void UIAnimationEditor::Close()
{
    // Discard all working changes and restore the object to its state at open.
    RestoreSnapshot();

    myIsOpen = false;
    mySceneObjectId = 0;
    myLiveScene = nullptr;
    myWorkingAnimData = {};
    myHasValidProperty = false;
    myRestPosition = { 0.f, 0.f };
    myRestRotation = 0.f;
    myIsPlaying = false;
    myPlayTime = 0.f;
}

void UIAnimationEditor::Save()
{
    if (!myHasValidProperty)
    {
        Close();
        return;
    }

    Tga::Scene* scene = GetActiveScene();
    if (!scene)
    {
        Close();
        return;
    }

    Tga::SceneObject* sceneObject = scene->GetSceneObject(mySceneObjectId);
    if (!sceneObject)
    {
        Close();
        return;
    }

    // Write the working copy back to the scene property store in one command.
    // This marks the scene dirty and triggers one rebuild.
    Tga::SceneProperty newProperty = mySourceProperty;
    newProperty.value = Tga::Property::Create<Tga::CopyOnWriteWrapper<Tga::UIAnimationData>>(Tga::CopyOnWriteWrapper<Tga::UIAnimationData>::Create(myWorkingAnimData));
    auto command = std::make_shared<ChangePropertyOverridesCommand>(mySceneObjectId, newProperty, myOverrideProperty);
    CommandManager::DoCommand(command);

    if (myOnDirty)
    {
        myOnDirty();
    }

    mySnapshot.valid = false;
    myIsOpen = false;
    mySceneObjectId = 0;
    myLiveScene = nullptr;
    myWorkingAnimData = {};
    myHasValidProperty = false;
    myRestPosition = { 0.f, 0.f };
    myRestRotation = 0.f;
    myIsPlaying = false;
    myPlayTime = 0.f;
}

//
// Draw
//

// ***** THIS FUNCTIONS HOLDS THE IMGUI WINDOW AND THE FUNCTIONALITY INSIDE IT. I AM LOOKING INTO BREAKING IT UP AND MAKING
// ***** IT MORE READABLE AND MANAGEABLE. FOR NOW, BE WARNED THAT THIS FUNCTION IS A BEAST. PROCEED WITH CAUTION. - FREDRIK

void UIAnimationEditor::Draw()
{
    if (!myIsOpen)
    {
        return;
    }
    if (!myLiveScene)
    {
        return;
    }

    if (myIsPlaying && myLiveScene)
    {
        const float dt = ImGui::GetIO().DeltaTime;
        myPlayTime += dt;

        float clipEnd = 0.f;
        Tga::UIAnimationClip* wc = GetWorkingClip();
        if (wc && !wc->keyframes.empty())
        {
            clipEnd = wc->keyframes.back().time;
        }

        if (myPlayTime > clipEnd)
        {
            if (wc && wc->loop)
            {
                myPlayTime = 0.f;
            }
            else
            {
                myPlayTime = clipEnd;
                myIsPlaying = false;
            }
        }

        myScrubTime = myPlayTime;

        const auto it = myLiveScene->GetGameObjectMap().find(mySceneObjectId);
        if (it != myLiveScene->GetGameObjectMap().end())
        {
            if (auto animator = it->second->GetComponent<UIAnimator_C>())
            {
                UIAnimator_C::AnimationFrame scrubStart;
                scrubStart.position = mySnapshot.position;
                scrubStart.size = mySnapshot.size;
                scrubStart.scale = mySnapshot.scale;
                scrubStart.color = mySnapshot.color;
                scrubStart.rotation = mySnapshot.rotation;
                scrubStart.valid = mySnapshot.valid;
                animator->Setup(myWorkingAnimData);
                animator->ScrubTo(mySelectedClip, myScrubTime, &scrubStart);
            }
        }
    }

    ImGui::SetNextWindowSize(ImVec2(500, 800), ImGuiCond_Once);

    bool open = myIsOpen;
    ImGui::Begin("Animation Editor", &open);

    if (!open && myIsOpen)
    {
        Close();
        ImGui::End();
        return;
    }

    if (ImGui::Button("Save & Close"))
    {
        Save();
        ImGui::End();
        return;
    }
    ImGui::SameLine();
    if (ImGui::Button("Discard & Close"))
    {
        Close();
        ImGui::End();
        return;
    }

    ImGui::Separator();

    const Tga::UIAnimationData& animData = myWorkingAnimData;
    const Tga::UIAnimationClip* selectedClip = nullptr;

    // Clip selector
    ImGui::Text("Clip:");
    ImGui::SameLine();
    const char* clipPreview = mySelectedClip.IsEmpty() ? "None" : mySelectedClip.GetString();

    if (ImGui::BeginCombo("##ClipSelect", clipPreview))
    {
        for (const auto& clip : animData.clips)
        {
            const bool selected = mySelectedClip == clip.name;
            char label[256];
            snprintf(label, sizeof(label), "%s  [%s]", clip.name.GetString(), magic_enum::enum_name(clip.trigger).data());
            if (ImGui::Selectable(label, selected))
            {
                mySelectedClip = clip.name;
                myScrubTime = 0.f;
                mySelectedKeyframeIndex = -1;
                myRestPosition = mySnapshot.position;
                myRestRotation = mySnapshot.rotation;
            }
        }
        ImGui::EndCombo();
    }

    ImGui::SameLine();
    if (ImGui::Button("+ Clip"))
    {
        ImGui::OpenPopup("##AddClip");
    }

    if (ImGui::BeginPopup("##AddClip"))
    {
        static char clipNameBuf[128] = "NewClip";
        static Tga::UIAnimationTrigger pendingTrigger = Tga::UIAnimationTrigger::None;

        ImGui::SetNextItemWidth(200.f);
        ImGui::InputText("##ClipName", clipNameBuf, sizeof(clipNameBuf), ImGuiInputTextFlags_AutoSelectAll);

        ImGui::Spacing();
        ImGui::Text("Trigger:");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(200.f);

        const char* currentTriggerName = magic_enum::enum_name(pendingTrigger).data();
        if (ImGui::BeginCombo("##NewClipTrigger", currentTriggerName))
        {
            auto drawHeader = [](const char* aLabel)
                {
                    ImGui::Separator();
                    ImGui::TextDisabled(aLabel);
                    ImGui::Separator();
                };

            auto drawTrigger = [&](Tga::UIAnimationTrigger aTrigger)
                {
                    bool selected = pendingTrigger == aTrigger;
                    if (ImGui::Selectable(magic_enum::enum_name(aTrigger).data(), selected))
                    {
                        pendingTrigger = aTrigger;
                    }
                    if (selected)
                    {
                        ImGui::SetItemDefaultFocus();
                    }
                };

            drawHeader("Interaction");
            drawTrigger(Tga::UIAnimationTrigger::None);
            drawTrigger(Tga::UIAnimationTrigger::OnHover);
            drawTrigger(Tga::UIAnimationTrigger::OnNormal);
            drawTrigger(Tga::UIAnimationTrigger::OnPress);
            drawTrigger(Tga::UIAnimationTrigger::OnClick);

            drawHeader("Value");
            drawTrigger(Tga::UIAnimationTrigger::OnValueLow);
            drawTrigger(Tga::UIAnimationTrigger::OnValueCriticalLow);
            drawTrigger(Tga::UIAnimationTrigger::OnValueHigh);
            drawTrigger(Tga::UIAnimationTrigger::OnValueCriticalHigh);

            drawHeader("Scene");
            drawTrigger(Tga::UIAnimationTrigger::OnTransitionIn);
            drawTrigger(Tga::UIAnimationTrigger::OnTransitionOut);

            ImGui::EndCombo();
        }

        ImGui::Spacing();
        if (ImGui::Button("Add") || ImGui::IsKeyPressed(ImGuiKey_Enter))
        {
            if (clipNameBuf[0] != '\0')
            {
                AddClip(Tga::StringRegistry::RegisterOrGetString(clipNameBuf), pendingTrigger);
                strncpy_s(clipNameBuf, "NewClip", sizeof(clipNameBuf));
                pendingTrigger = Tga::UIAnimationTrigger::None;
                ImGui::CloseCurrentPopup();
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel"))
        {
            pendingTrigger = Tga::UIAnimationTrigger::None;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    if (!mySelectedClip.IsEmpty())
    {
        for (const auto& clip : animData.clips)
        {
            if (clip.name == mySelectedClip)
            {
                selectedClip = &clip;
                break;
            }
        }
    }

    if (selectedClip)
    {
        ImGui::Separator();

        // Apply to
        ImGui::Text("Apply to:");
        ImGui::SameLine();
        bool animSelf = selectedClip->animateSelf;
        if (ImGui::Checkbox("This Object##apply", &animSelf))
        {
            SetClipAnimateSelf(animSelf);
        }
        ImGui::SameLine();
        bool animChildren = selectedClip->animateChildren;
        if (ImGui::Checkbox("Children##apply", &animChildren))
        {
            SetClipAnimateChildren(animChildren);
        }

        // Animate flags
        ImGui::Text("Animate:");
        ImGui::SameLine();

        bool animPos = selectedClip->animatePosition;
        bool animSize = selectedClip->animateSize;
        bool animScale = selectedClip->animateScale;
        bool animColor = selectedClip->animateColor;
        bool animRot = selectedClip->animateRotation;
        bool animShader = selectedClip->animateShaderParam;

        if (ImGui::Checkbox("Pos##anim", &animPos)) { SetClipAnimateFlags(animPos, animSize, animScale, animColor, animRot, animShader, selectedClip->animateChildren, selectedClip->animateSelf); }
        ImGui::SameLine();
        bool relPos = selectedClip->relativePosition;
        if (ImGui::Checkbox("R##relPos", &relPos)) { SetClipRelativePosition(relPos); }
        if (ImGui::IsItemHovered()) { ImGui::SetTooltip("Relative position — offset from current position"); }
        ImGui::SameLine();
        if (ImGui::Checkbox("Size##anim", &animSize)) { SetClipAnimateFlags(animPos, animSize, animScale, animColor, animRot, animShader, selectedClip->animateChildren, selectedClip->animateSelf); }
        ImGui::SameLine();
        if (ImGui::Checkbox("Scale##anim", &animScale)) { SetClipAnimateFlags(animPos, animSize, animScale, animColor, animRot, animShader, selectedClip->animateChildren, selectedClip->animateSelf); }
        ImGui::SameLine();
        if (ImGui::Checkbox("Color##anim", &animColor)) { SetClipAnimateFlags(animPos, animSize, animScale, animColor, animRot, animShader, selectedClip->animateChildren, selectedClip->animateSelf); }
        ImGui::SameLine();
        if (ImGui::Checkbox("Rot##anim", &animRot)) { SetClipAnimateFlags(animPos, animSize, animScale, animColor, animRot, animShader, selectedClip->animateChildren, selectedClip->animateSelf); }
        ImGui::SameLine();
        bool relRot = selectedClip->relativeRotation;
        if (ImGui::Checkbox("R##relRot", &relRot)) { SetClipRelativeRotation(relRot); }
        if (ImGui::IsItemHovered()) { ImGui::SetTooltip("Relative rotation — offset from current rotation"); }
        ImGui::SameLine();
        if (ImGui::Checkbox("Shader##anim", &animShader)) { SetClipAnimateFlags(animPos, animSize, animScale, animColor, animRot, animShader, selectedClip->animateChildren, selectedClip->animateSelf); }

        // Options
        ImGui::Text("Options:");
        ImGui::SameLine();
        bool loop = selectedClip->loop;
        if (ImGui::Checkbox("Loop##opt", &loop))
        {
            SetClipLoop(loop);
        }
        ImGui::SameLine();
        if (ImGui::Button("Delete Clip"))
        {
            DeleteClip(mySelectedClip);
            ImGui::End();
            return;
        }
        ImGui::SameLine();
        if (ImGui::Button("Rename"))
        {
            ImGui::OpenPopup("##RenameClip");
        }

        if (ImGui::BeginPopup("##RenameClip"))
        {
            static char renameBuf[128];
            strncpy_s(renameBuf, mySelectedClip.GetString(), sizeof(renameBuf));
            ImGui::SetNextItemWidth(200.f);
            ImGui::InputText("##RenameName", renameBuf, sizeof(renameBuf), ImGuiInputTextFlags_AutoSelectAll);
            ImGui::SameLine();
            if (ImGui::Button("OK") || ImGui::IsKeyPressed(ImGuiKey_Enter))
            {
                if (renameBuf[0] != '\0')
                {
                    RenameClip(mySelectedClip, Tga::StringRegistry::RegisterOrGetString(renameBuf));
                    ImGui::CloseCurrentPopup();
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel"))
            {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }

        // Timeline
        ImGui::Separator();
        ImGui::Text("Timeline:");
        ImGui::TextDisabled("Double-click or press Add Keyframe to add  |  Click diamond to select  |  Right-click to delete");

        // Play/pause
        if (ImGui::Button(myIsPlaying ? "Pause" : "Play"))
        {
            myIsPlaying = !myIsPlaying;
            if (myIsPlaying)
            {
                myPlayTime = myScrubTime;
                mySelectedKeyframeIndex = -1;
            }
        }
        ImGui::SameLine();
        ImGui::Text("%.2fs", myScrubTime);

        // Space bar toggles play/pause when the window is focused
        if (ImGui::IsWindowFocused() && ImGui::IsKeyPressed(ImGuiKey_Space))
        {
            myIsPlaying = !myIsPlaying;
            if (myIsPlaying)
            {
                myPlayTime = myScrubTime;
                mySelectedKeyframeIndex = -1;
            }
        }

        const float timelineHeight = 120.f;
        const float headerHeight = 16.f;
        const float diamondSize = 7.f;
        const float minClipEnd = 1.f;

        float clipEnd = selectedClip->keyframes.empty()
            ? minClipEnd
            : std::max(selectedClip->keyframes.back().time, minClipEnd);

        ImVec2      canvasPos = ImGui::GetCursorScreenPos();
        float       canvasW = ImGui::GetContentRegionAvail().x;
        ImDrawList* dl = ImGui::GetWindowDrawList();

        // Background
        dl->AddRectFilled(canvasPos,
            ImVec2(canvasPos.x + canvasW, canvasPos.y + timelineHeight),
            IM_COL32(30, 30, 30, 255));
        dl->AddRect(canvasPos,
            ImVec2(canvasPos.x + canvasW, canvasPos.y + timelineHeight),
            IM_COL32(80, 80, 80, 255));

        // Time axis ticks
        const int numTicks = 10;
        for (int i = 0; i <= numTicks; i++)
        {
            const float t = (float)i / (float)numTicks;
            const float x = canvasPos.x + t * canvasW;
            const float t2 = t * clipEnd;
            dl->AddLine(
                ImVec2(x, canvasPos.y + timelineHeight - headerHeight),
                ImVec2(x, canvasPos.y + timelineHeight),
                IM_COL32(120, 120, 120, 255));
            char buf[16];
            snprintf(buf, sizeof(buf), "%.2fs", t2);
            dl->AddText(
                ImVec2(x + 2.f, canvasPos.y + timelineHeight - headerHeight + 2.f),
                IM_COL32(180, 180, 180, 255), buf);
        }

        auto timeToX = [&](float t) -> float
            {
                return canvasPos.x + (t / clipEnd) * canvasW;
            };
        auto xToTime = [&](float x) -> float
            {
                return std::clamp((x - canvasPos.x) / canvasW * clipEnd, 0.f, clipEnd);
            };

        // Helper: bake interpolated state into live image at a given time
        auto bakeStateAtTime = [&](float t)
            {
                auto it = myLiveScene->GetGameObjectMap().find(mySceneObjectId);
                if (it != myLiveScene->GetGameObjectMap().end())
                {
                    if (auto animator = it->second->GetComponent<UIAnimator_C>())
                    {
                        UIAnimator_C::AnimationFrame scrubStart;
                        scrubStart.position = mySnapshot.position;
                        scrubStart.size = mySnapshot.size;
                        scrubStart.scale = mySnapshot.scale;
                        scrubStart.color = mySnapshot.color;
                        scrubStart.rotation = mySnapshot.rotation;
                        scrubStart.valid = mySnapshot.valid;
                        animator->Setup(myWorkingAnimData);
                        animator->ScrubTo(mySelectedClip, t, &scrubStart);
                    }
                }
            };

        auto selectKeyframe = [&](int ki)
            {
                mySelectedKeyframeIndex = ki;
                myCurrentTime = selectedClip->keyframes[ki].time;
                myScrubTime = myCurrentTime;

                auto liveIt = myLiveScene->GetGameObjectMap().find(mySceneObjectId);
                if (liveIt != myLiveScene->GetGameObjectMap().end())
                {
                    auto animator = liveIt->second->GetComponent<UIAnimator_C>();
                    if (animator && !animator->GetAnimatables().empty())
                    {
                        Tga::UIAnimatable* animatable = animator->GetAnimatables()[0];
                        const auto& kf = selectedClip->keyframes[ki];

                        animatable->SetSize(kf.targetSize);
                        animatable->SetScale(kf.targetScale);
                        animatable->SetColor(kf.targetColor);

                        if (auto* img = dynamic_cast<UIImage_C*>(animatable))
                        {
                            img->SetShaderParam(kf.targetShaderParam);
                        }

                        if (selectedClip->animatePosition)
                        {
                            if (selectedClip->relativePosition)
                            {
                                animatable->SetPosition({
                                    mySnapshot.position.x + kf.targetPosition.x,
                                    mySnapshot.position.y + kf.targetPosition.y });
                                myRestPosition = mySnapshot.position;
                                if (ki > 0)
                                {
                                    myRestPosition.x += selectedClip->keyframes[ki - 1].targetPosition.x;
                                    myRestPosition.y += selectedClip->keyframes[ki - 1].targetPosition.y;
                                }
                            }
                            else
                            {
                                animatable->SetPosition(kf.targetPosition);
                                myRestPosition = mySnapshot.position;
                            }
                        }

                        if (selectedClip->animateRotation)
                        {
                            if (selectedClip->relativeRotation)
                            {
                                animatable->SetRotation(mySnapshot.rotation + kf.targetRotation);
                            }
                            else
                            {
                                animatable->SetRotation(kf.targetRotation);
                            }
                            myRestRotation = selectedClip->relativeRotation && ki > 0
                                ? mySnapshot.rotation + selectedClip->keyframes[ki - 1].targetRotation
                                : mySnapshot.rotation;
                        }
                    }
                }
            };

        // Helper: add a keyframe at targetTime (nudges if occupied), returns index
        auto addKeyframeAtTime = [&](float aTargetTime) -> int
            {
                // Nudge if occupied
                bool occupied = true;
                while (occupied)
                {
                    occupied = false;
                    for (const auto& kf : selectedClip->keyframes)
                    {
                        if (std::abs(kf.time - aTargetTime) < 0.01f)
                        {
                            aTargetTime += 0.15f;
                            occupied = true;
                            break;
                        }
                    }
                }

                myCurrentTime = aTargetTime;

                // Bake interpolated state if keyframes exist, otherwise use live image
                if (!selectedClip->keyframes.empty())
                {
                    bakeStateAtTime(myCurrentTime);
                }

                CaptureKeyframe();

                // Find and return the new keyframe index
                Tga::UIAnimationClip* wc = GetWorkingClip();
                if (wc)
                {
                    for (int ki = 0; ki < (int)wc->keyframes.size(); ki++)
                    {
                        if (std::abs(wc->keyframes[ki].time - myCurrentTime) < 0.01f)
                        {
                            return ki;
                        }
                    }
                }
                return -1;
            };

        // Keyframe diamonds
        const float kfY = canvasPos.y + (timelineHeight - headerHeight) * 0.5f;

        for (int ki = 0; ki < static_cast<int>(selectedClip->keyframes.size()); ki++)
        {
            const float  kx = timeToX(selectedClip->keyframes[ki].time);
            const bool   sel = (ki == mySelectedKeyframeIndex);
            ImVec2 p(kx, kfY);
            ImU32  fillCol = sel ? IM_COL32(255, 200, 50, 255) : IM_COL32(180, 180, 180, 255);
            ImU32  rimCol = IM_COL32(255, 255, 255, 180);

            dl->AddQuadFilled(
                ImVec2(p.x, p.y - diamondSize),
                ImVec2(p.x + diamondSize, p.y),
                ImVec2(p.x, p.y + diamondSize),
                ImVec2(p.x - diamondSize, p.y),
                fillCol);
            dl->AddQuad(
                ImVec2(p.x, p.y - diamondSize),
                ImVec2(p.x + diamondSize, p.y),
                ImVec2(p.x, p.y + diamondSize),
                ImVec2(p.x - diamondSize, p.y),
                rimCol, 1.f);
        }

        // Scrub line
        {
            const float sx = timeToX(myScrubTime);
            dl->AddLine(
                ImVec2(sx, canvasPos.y),
                ImVec2(sx, canvasPos.y + timelineHeight - headerHeight),
                IM_COL32(80, 200, 255, 255), 2.5f);
            dl->AddTriangleFilled(
                ImVec2(sx - 8.f, canvasPos.y),
                ImVec2(sx + 8.f, canvasPos.y),
                ImVec2(sx, canvasPos.y + 12.f),
                IM_COL32(80, 200, 255, 255));
            dl->AddTriangle(
                ImVec2(sx - 8.f, canvasPos.y),
                ImVec2(sx + 8.f, canvasPos.y),
                ImVec2(sx, canvasPos.y + 12.f),
                IM_COL32(180, 230, 255, 255), 1.f);
        }

        // Interaction
        ImGui::InvisibleButton("##timeline", ImVec2(canvasW, timelineHeight));
        const bool   timelineHovered = ImGui::IsItemHovered();
        ImVec2 mouse = ImGui::GetIO().MousePos;

        static int   draggingKf = -1;
        static bool  draggingScrub = false;
        static float dragStartMouseX = 0.f;
        static bool  dragThresholdMet = false;

        // Double click — add keyframe at mouse position
        if (timelineHovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
        {
            bool hitExisting = false;
            for (const auto& kf : selectedClip->keyframes)
            {
                const float dx = std::abs(timeToX(kf.time) - mouse.x);
                const float dy = std::abs(kfY - mouse.y);
                if (dx < diamondSize * 2.f && dy < diamondSize * 1.5f)
                {
                    hitExisting = true;
                    break;
                }
            }

            if (!hitExisting)
            {
                draggingKf = -1;
                draggingScrub = false;
                dragThresholdMet = false;

                const int newKi = addKeyframeAtTime(xToTime(mouse.x));
                if (newKi >= 0)
                {
                    for (const auto& clip : animData.clips)
                    {
                        if (clip.name == mySelectedClip)
                        {
                            selectedClip = &clip;
                            break;
                        }
                    }
                    selectKeyframe(newKi);
                }
            }
        }
        else if (timelineHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
        {
            int   hit = -1;
            float bestDist = diamondSize * 2.f;
            for (int ki = 0; ki < static_cast<int>(selectedClip->keyframes.size()); ki++)
            {
                const float dx = std::abs(timeToX(selectedClip->keyframes[ki].time) - mouse.x);
                const float dy = std::abs(kfY - mouse.y);
                if (dx < bestDist && dy < diamondSize * 1.5f)
                {
                    bestDist = dx;
                    hit = ki;
                }
            }

            if (hit >= 0)
            {
                if (mySelectedKeyframeIndex != hit)
                {
                    selectKeyframe(hit);
                }
                draggingKf = hit;
                dragStartMouseX = mouse.x;
                dragThresholdMet = false;
            }
            else
            {
                mySelectedKeyframeIndex = -1;
                draggingScrub = true;
                myScrubTime = xToTime(mouse.x);
            }
        }

        // Drag keyframe horizontally — only move once threshold is met
        if (draggingKf >= 0 && ImGui::IsMouseDown(ImGuiMouseButton_Left))
        {
            if (!dragThresholdMet && std::abs(mouse.x - dragStartMouseX) > 4.f)
            {
                dragThresholdMet = true;
            }

            if (dragThresholdMet)
            {
                const float newTime = xToTime(mouse.x);
                const float minT = draggingKf > 0 ? selectedClip->keyframes[draggingKf - 1].time + 0.01f : 0.f;
                const float maxT = draggingKf < static_cast<int>(selectedClip->keyframes.size()) - 1 ? selectedClip->keyframes[draggingKf + 1].time - 0.01f : 60.f;
                Tga::UIAnimationClip* workingClip = GetWorkingClip();
                if (workingClip)
                {
                    workingClip->keyframes[draggingKf].time = std::clamp(newTime, minT, maxT);
                    myCurrentTime = workingClip->keyframes[draggingKf].time;
                }
            }
        }
        else if (ImGui::IsMouseReleased(ImGuiMouseButton_Left))
        {
            draggingKf = -1;
            draggingScrub = false;
            dragThresholdMet = false;
        }

        // Drag scrub line
        if (draggingScrub && ImGui::IsMouseDown(ImGuiMouseButton_Left))
        {
            myScrubTime = xToTime(mouse.x);
        }

        // Apply scrub to live object
        if (draggingScrub && myLiveScene)
        {
            bakeStateAtTime(myScrubTime);
        }
        myIsScrubbing = draggingScrub;

        // Right click to delete diamond
        if (timelineHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right))
        {
            for (int ki = 0; ki < static_cast<int>(selectedClip->keyframes.size()); ki++)
            {
                if (std::abs(timeToX(selectedClip->keyframes[ki].time) - mouse.x) < diamondSize * 2.f)
                {
                    DeleteKeyframe(ki);
                    if (mySelectedKeyframeIndex == ki)
                    {
                        mySelectedKeyframeIndex = -1;
                    }
                    else if (mySelectedKeyframeIndex > ki)
                    {
                        mySelectedKeyframeIndex--;
                    }
                    break;
                }
            }
        }

        if (selectedClip->keyframes.empty())
        {
            ImGui::TextDisabled("No keyframes yet.");
        }

        // Ease selector for selected keyframe
        if (mySelectedKeyframeIndex >= 0 &&
            mySelectedKeyframeIndex < static_cast<int>(selectedClip->keyframes.size()))
        {
            constexpr auto easeNames = magic_enum::enum_names<Tga::UIEaseType>();
            std::array<const char*, easeNames.size()> easeArr{};
            for (size_t i = 0; i < easeNames.size(); i++)
            {
                easeArr[i] = easeNames[i].data();
            }
            int selectedEase = static_cast<int>(selectedClip->keyframes[mySelectedKeyframeIndex].easeType);
            ImGui::Text("Ease:");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(160.f);
            if (ImGui::Combo("##Ease", &selectedEase, easeArr.data(), (int)easeArr.size()))
            {
                SetKeyframeEase(mySelectedKeyframeIndex, static_cast<Tga::UIEaseType>(selectedEase));
            }
        }

        // Add Keyframe button
        ImGui::Separator();
        ImGui::Text("Scrub: %.2fs", myScrubTime);
        ImGui::SameLine();
        if (ImGui::Button("Add Keyframe"))
        {
            const int newKi = addKeyframeAtTime(myScrubTime);
            if (newKi >= 0)
            {
                for (const auto& clip : animData.clips)
                {
                    if (clip.name == mySelectedClip)
                    {
                        selectedClip = &clip;
                        break;
                    }
                }
                selectKeyframe(newKi);
            }
        }
    }
    else
    {
        ImGui::TextDisabled("Select a clip to start editing.");
    }

    // Live Edit
    if (!myIsScrubbing && !myIsPlaying && myLiveScene)
    {
        ImGui::Separator();

        if (mySelectedKeyframeIndex >= 0 && selectedClip &&
            mySelectedKeyframeIndex < static_cast<int>(selectedClip->keyframes.size()))
        {
            ImGui::Text("Live Edit -> keyframe %d", mySelectedKeyframeIndex);
            ImGui::TextDisabled("Changes apply directly to the selected keyframe");
        }
        else
        {
            ImGui::Text("Live Edit");
            ImGui::TextDisabled("Pose the element, then press Add Keyframe");
        }

        ImGui::Spacing();

        auto liveIt = myLiveScene->GetGameObjectMap().find(mySceneObjectId);
        if (liveIt != myLiveScene->GetGameObjectMap().end())
        {
            auto animator = liveIt->second->GetComponent<UIAnimator_C>();
            if (animator && !animator->GetAnimatables().empty())
            {
                Tga::UIAnimatable* animatable = animator->GetAnimatables()[0];
                UIImage_C* img = dynamic_cast<UIImage_C*>(animatable);

                const bool relPos = selectedClip && selectedClip->relativePosition;
                const bool relRot = selectedClip && selectedClip->relativeRotation;

                Tga::UIAnimationClip* wc = GetWorkingClip();
                const bool hasSelectedKf = wc &&
                    mySelectedKeyframeIndex >= 0 &&
                    mySelectedKeyframeIndex < static_cast<int>(wc->keyframes.size());

                // Position
                float posArr[2];
                if (relPos)
                {
                    posArr[0] = animatable->GetPosition().x - myRestPosition.x;
                    posArr[1] = animatable->GetPosition().y - myRestPosition.y;
                }
                else
                {
                    posArr[0] = animatable->GetPosition().x;
                    posArr[1] = animatable->GetPosition().y;
                }

                if (ImGui::DragFloat2(relPos ? "Position (offset)##live" : "Position##live", posArr, 1.f))
                {
                    if (relPos)
                    {
                        animatable->SetPosition({ myRestPosition.x + posArr[0], myRestPosition.y + posArr[1] });
                    }
                    else
                    {
                        animatable->SetPosition({ posArr[0], posArr[1] });
                    }

                    if (hasSelectedKf)
                    {
                        auto& kf = wc->keyframes[mySelectedKeyframeIndex];
                        kf.targetPosition.x = relPos ? animatable->GetPosition().x - mySnapshot.position.x : animatable->GetPosition().x;
                        kf.targetPosition.y = relPos ? animatable->GetPosition().y - mySnapshot.position.y : animatable->GetPosition().y;
                    }
                }

                // Rotation
                float rotVal = relRot ? animatable->GetRotation() - myRestRotation : animatable->GetRotation();

                if (ImGui::DragFloat(relRot ? "Rotation (offset)##live" : "Rotation##live",
                    &rotVal, 0.5f, -360.f, 360.f, "%.1f deg"))
                {
                    if (relRot)
                    {
                        animatable->SetRotation(myRestRotation + rotVal);
                    }
                    else
                    {
                        animatable->SetRotation(rotVal);
                    }

                    if (hasSelectedKf)
                    {
                        auto& kf = wc->keyframes[mySelectedKeyframeIndex];
                        kf.targetRotation = relRot
                            ? animatable->GetRotation() - mySnapshot.rotation
                            : animatable->GetRotation();
                    }
                }

                // Size
                Tga::Vector2f size = animatable->GetSize();
                float sizeArr[2] = { size.x, size.y };
                if (ImGui::DragFloat2("Size##live", sizeArr, 1.f, 0.f, 9999.f))
                {
                    animatable->SetSize({ sizeArr[0], sizeArr[1] });
                    if (hasSelectedKf)
                    {
                        wc->keyframes[mySelectedKeyframeIndex].targetSize = animatable->GetSize();
                    }
                }

                // Scale
                Tga::Vector2f scale = animatable->GetScale();
                float scaleArr[2] = { scale.x, scale.y };
                if (ImGui::DragFloat2("Scale##live", scaleArr, 0.01f, 0.f, 100.f))
                {
                    animatable->SetScale({ scaleArr[0], scaleArr[1] });
                    if (hasSelectedKf)
                    {
                        wc->keyframes[mySelectedKeyframeIndex].targetScale = animatable->GetScale();
                    }
                }

                // Color
                Tga::Color color = animatable->GetColor();
                float colorArr[4] = { color.myR, color.myG, color.myB, color.myA };
                if (ImGui::ColorEdit4("Color##live", colorArr, ImGuiColorEditFlags_Float))
                {
                    animatable->SetColor({ colorArr[0], colorArr[1], colorArr[2], colorArr[3] });
                    if (hasSelectedKf)
                    {
                        wc->keyframes[mySelectedKeyframeIndex].targetColor = animatable->GetColor();
                    }
                }

                // Shader Param — UIImage_C only
                if (img)
                {
                    Tga::Vector4f param = img->GetShaderParam();
                    float paramArr[4] = { param.x, param.y, param.z, param.w };
                    if (ImGui::DragFloat4("Shader Param##live", paramArr, 0.01f))
                    {
                        img->SetShaderParam({ paramArr[0], paramArr[1], paramArr[2], paramArr[3] });
                        if (hasSelectedKf)
                        {
                            wc->keyframes[mySelectedKeyframeIndex].targetShaderParam = img->GetShaderParam();
                        }
                    }
                }
            }
        }
    }

    ImGui::End();
}

//
// Keyframe operations — all mutate myWorkingAnimData directly
//

void UIAnimationEditor::CaptureKeyframe()
{
    if (!myLiveScene || mySelectedClip.IsEmpty())
    {
        return;
    }

    auto liveIt = myLiveScene->GetGameObjectMap().find(mySceneObjectId);
    if (liveIt == myLiveScene->GetGameObjectMap().end())
    {
        return;
    }

    auto animator = liveIt->second->GetComponent<UIAnimator_C>();
    if (!animator || animator->GetAnimatables().empty())
    {
        return;
    }

    Tga::UIAnimatable* animatable = animator->GetAnimatables()[0];

    Tga::UIAnimationClip* clip = GetWorkingClip();
    if (!clip)
    {
        return;
    }

    Tga::UIKeyFrame kf;
    kf.time = myCurrentTime;
    kf.targetSize = animatable->GetSize();
    kf.targetScale = animatable->GetScale();
    kf.targetColor = animatable->GetColor();

    if (auto* img = dynamic_cast<UIImage_C*>(animatable))
    {
        kf.targetShaderParam = img->GetShaderParam();
    }

    if (clip->relativePosition)
    {
        kf.targetPosition.x = animatable->GetPosition().x - mySnapshot.position.x;
        kf.targetPosition.y = animatable->GetPosition().y - mySnapshot.position.y;
    }
    else
    {
        kf.targetPosition = animatable->GetPosition();
    }

    if (clip->relativeRotation)
    {
        kf.targetRotation = animatable->GetRotation() - mySnapshot.rotation;
    }
    else
    {
        kf.targetRotation = animatable->GetRotation();
    }

    bool replaced = false;
    for (auto& existingKf : clip->keyframes)
    {
        if (std::abs(existingKf.time - myCurrentTime) < 0.01f)
        {
            existingKf = kf;
            replaced = true;
            break;
        }
    }

    if (!replaced)
    {
        clip->keyframes.push_back(kf);
        std::sort(clip->keyframes.begin(), clip->keyframes.end(),
            [](const Tga::UIKeyFrame& a, const Tga::UIKeyFrame& b)
            {
                return a.time < b.time;
            });
    }
}

void UIAnimationEditor::DeleteKeyframe(const int aKeyframeIndex)
{
    Tga::UIAnimationClip* clip = GetWorkingClip();
    if (!clip)
    {
        return;
    }

    if (aKeyframeIndex >= 0 && aKeyframeIndex < static_cast<int>(clip->keyframes.size()))
    {
        clip->keyframes.erase(clip->keyframes.begin() + aKeyframeIndex);
    }
}

void UIAnimationEditor::SetKeyframeEase(const int aKeyframeIndex, const Tga::UIEaseType aEaseType)
{
    Tga::UIAnimationClip* clip = GetWorkingClip();
    if (!clip)
    {
        return;
    }

    if (aKeyframeIndex >= 0 && aKeyframeIndex < static_cast<int>(clip->keyframes.size()))
    {
        clip->keyframes[aKeyframeIndex].easeType = aEaseType;
    }
}

//
// Clip operations — all mutate myWorkingAnimData directly, no commands
//

void UIAnimationEditor::AddClip(const Tga::StringId aName, const Tga::UIAnimationTrigger aTrigger)
{
    Tga::UIAnimationClip newClip;
    newClip.name = aName;
    newClip.trigger = aTrigger;
    myWorkingAnimData.clips.push_back(newClip);
    mySelectedClip = aName;
    myRestPosition = mySnapshot.position;
    myRestRotation = mySnapshot.rotation;
}

void UIAnimationEditor::DeleteClip(const Tga::StringId aClipName)
{
    auto it = std::find_if(myWorkingAnimData.clips.begin(), myWorkingAnimData.clips.end(),
        [&](const Tga::UIAnimationClip& c) { return c.name == aClipName; });

    if (it != myWorkingAnimData.clips.end())
    {
        myWorkingAnimData.clips.erase(it);
    }

    if (mySelectedClip == aClipName)
    {
        mySelectedClip = {};
    }
}

void UIAnimationEditor::RenameClip(const Tga::StringId aOldName, const Tga::StringId aNewName)
{
    for (auto& clip : myWorkingAnimData.clips)
    {
        if (clip.name == aOldName)
        {
            clip.name = aNewName;
            break;
        }
    }
    if (mySelectedClip == aOldName)
    {
        mySelectedClip = aNewName;
    }
}

void UIAnimationEditor::SetClipLoop(const bool aLoop)
{
    Tga::UIAnimationClip* clip = GetWorkingClip();
    if (clip)
    {
        clip->loop = aLoop;
    }
}

void UIAnimationEditor::SetClipAnimateChildren(const bool aAnimateChildren)
{
    Tga::UIAnimationClip* clip = GetWorkingClip();
    if (clip)
    {
        clip->animateChildren = aAnimateChildren;
    }
}

void UIAnimationEditor::SetClipAnimateSelf(const bool aAnimateSelf)
{
    Tga::UIAnimationClip* clip = GetWorkingClip();
    if (clip)
    {
        clip->animateSelf = aAnimateSelf;
    }
}

void UIAnimationEditor::SetClipRelativePosition(const bool aRelative)
{
    Tga::UIAnimationClip* clip = GetWorkingClip();
    if (clip)
    {
        clip->relativePosition = aRelative;
    }
}

void UIAnimationEditor::SetClipRelativeRotation(const bool aRelative)
{
    Tga::UIAnimationClip* clip = GetWorkingClip();
    if (clip)
    {
        clip->relativeRotation = aRelative;
    }
}

void UIAnimationEditor::SetClipAnimateFlags(
    const bool aPosition, const bool aSize, const bool aScale, const bool aColor,
    const bool aRotation, const bool aShaderParams, const bool aAnimateChildren, const bool aAnimateSelf)
{
    Tga::UIAnimationClip* clip = GetWorkingClip();
    if (!clip)
    {
        return;
    }

    clip->animatePosition = aPosition;
    clip->animateSize = aSize;
    clip->animateScale = aScale;
    clip->animateColor = aColor;
    clip->animateRotation = aRotation;
    clip->animateShaderParam = aShaderParams;
    clip->animateChildren = aAnimateChildren;
    clip->animateSelf = aAnimateSelf;
}