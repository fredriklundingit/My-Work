#include "stdafx.h"
#include "SceneBuilder.h"
#include "UIScene.h"
#include "Objects/GameObject.h"
#include "Render/RenderManager.h"
#include "Render/RenderResources.h"

#include <tge/components/UI/UIButton_C.h>
#include <tge/components/UI/UIImage_C.h>
#include <tge/components/UI/UIPanel_C.h>
#include <tge/components/UI/UIRelationship_C.h>
#include <tge/components/UI/UISlider_C.h>
#include <tge/components/UI/UIText_C.h>
#include <tge/components/UI/UIToggle_C.h>
#include <tge/components/UI/UIAnimator_C.h>
#include <tge/scene/ScenePropertyTypes.h>
#include <tge/ui/UIUtilities.h>
#include "../States/StateStack.h"

#include <tge/components/UI/UIAudio_C.h>
#include <tge/components/UI/UIBinding_C.h>

using namespace Tga;

std::shared_ptr<UIScene> NCE::SceneBuilder::BuildUIScene(Tga::Scene& aScene, Tga::SceneObjectDefinitionManager& aDefinitionManager, RenderManager& aRenderManager, StateStack* aStateStack)
{
    RenderResources& renderResources = aRenderManager.GetRenderResources();
    std::shared_ptr<UIScene> scene = std::make_shared<UIScene>();

    float refWidth = UIDefaultReferenceWidth;
    float refHeight = UIDefaultReferenceHeight;

    const auto& objects = aScene.GetSceneObjects();

    // First pass — find canvas and extract ref res
    for (const auto& object : objects | std::views::values)
    {
        std::vector<ScenePropertyDefinition> properties;
        object->CalculateCombinedPropertySet(aDefinitionManager, properties);

        for (auto& property : properties)
        {
            if (property.type == GetPropertyType<CopyOnWriteWrapper<UICanvasData>>())
            {
                const UICanvasData& canvasData = property.value.Get<CopyOnWriteWrapper<UICanvasData>>()->Get();
                refWidth = canvasData.referenceResolution.x;
                refHeight = canvasData.referenceResolution.y;
            }
            if (property.type == GetPropertyType<CopyOnWriteWrapper<SceneReference>>())
            {
                const SceneReference& backgroundScene = property.value.Get<CopyOnWriteWrapper<SceneReference>>()->Get();

                if (backgroundScene.enabled)
                {
                    scene->SetBackgroundScenePath(backgroundScene.path);
                }
            }
        }
    }

    scene->Init(refWidth, refHeight);

    std::unordered_map<StringId, UITransformData> transformsByName;
    for (const auto& [id, object] : objects)
    {
        std::vector<ScenePropertyDefinition> properties;
        object->CalculateCombinedPropertySet(aDefinitionManager, properties);
        for (auto& property : properties)
        {
            if (property.type == GetPropertyType<CopyOnWriteWrapper<UITransformData>>())
            {
                transformsByName[StringRegistry::RegisterOrGetString(object->GetName())] =
                    property.value.Get<CopyOnWriteWrapper<UITransformData>>()->Get();
            }
        }
    }

    std::unordered_map<StringId, std::shared_ptr<GameObject>> objectsByName;

    // Second pass — build game objects
    for (const auto& [id, object] : objects)
    {
        std::vector<ScenePropertyDefinition> properties;
        object->CalculateCombinedPropertySet(aDefinitionManager, properties);

        const UITransformData* uiTransform = nullptr;
        const UIImageData* uiImage = nullptr;
        const UIButtonData* uiButton = nullptr;
        const UIPanelData* uiPanel = nullptr;
        const UITextData* uiText = nullptr;
        const UISliderData* uiSlider = nullptr;
        const UIToggleData* uiToggle = nullptr;
        const UIAnimationData* uiAnimationData = nullptr;
        const UIAudioData* uiAudioData = nullptr;
        const UIBindingData* uiBindingData = nullptr;

        for (auto& property : properties)
        {
            if (property.type == GetPropertyType<CopyOnWriteWrapper<UITransformData>>())
                uiTransform = &property.value.Get<CopyOnWriteWrapper<UITransformData>>()->Get();
            else if (property.type == GetPropertyType<CopyOnWriteWrapper<UIImageData>>())
                uiImage = &property.value.Get<CopyOnWriteWrapper<UIImageData>>()->Get();
            else if (property.type == GetPropertyType<CopyOnWriteWrapper<UIButtonData>>())
                uiButton = &property.value.Get<CopyOnWriteWrapper<UIButtonData>>()->Get();
            else if (property.type == GetPropertyType<CopyOnWriteWrapper<UIPanelData>>())
                uiPanel = &property.value.Get<CopyOnWriteWrapper<UIPanelData>>()->Get();
            else if (property.type == GetPropertyType<CopyOnWriteWrapper<UITextData>>())
                uiText = &property.value.Get<CopyOnWriteWrapper<UITextData>>()->Get();
            else if (property.type == GetPropertyType<CopyOnWriteWrapper<UISliderData>>())
                uiSlider = &property.value.Get<CopyOnWriteWrapper<UISliderData>>()->Get();
            else if (property.type == GetPropertyType<CopyOnWriteWrapper<UIToggleData>>())
                uiToggle = &property.value.Get<CopyOnWriteWrapper<UIToggleData>>()->Get();
            else if (property.type == GetPropertyType<CopyOnWriteWrapper<UIAnimationData>>())
                uiAnimationData = &property.value.Get<CopyOnWriteWrapper<UIAnimationData>>()->Get();
            else if (property.type == GetPropertyType<CopyOnWriteWrapper<UIAudioData>>())
                uiAudioData = &property.value.Get<CopyOnWriteWrapper<UIAudioData>>()->Get();
            else if (property.type == GetPropertyType<CopyOnWriteWrapper<UIBindingData>>())
                uiBindingData = &property.value.Get<CopyOnWriteWrapper<UIBindingData>>()->Get();
        }

        if (!uiTransform || !uiTransform->visible)
        {
            continue;
        }

        auto gameObject = std::make_shared<GameObject>();

        Tga::Vector2f anchorSpace = { refWidth, refHeight };
        if (!uiTransform->parentName.IsEmpty())
        {
            const auto it = transformsByName.find(uiTransform->parentName);
            if (it != transformsByName.end())
            {
                anchorSpace = it->second.size;
            }
        }
        Tga::Vector2f anchorPoint = GetAnchorPoint(uiTransform->anchorPreset, anchorSpace.x, anchorSpace.y);

        gameObject->SetTransform(object->GetTransform());
        gameObject->SetPosition({
            object->GetTransform().GetPosition().x + anchorPoint.x,
            object->GetTransform().GetPosition().y + anchorPoint.y,
            static_cast<float>(uiTransform->sortOrder) * 0.01f
            });

        gameObject->SetName(object->GetName());

        if (uiImage)
        {
            auto imgComp = gameObject->AddComponent<UIImage_C>();
            imgComp->Setup(*uiTransform, *uiImage);

            if (!uiImage->customShaderPath.IsEmpty())
            {
                Tga::StringId shaderID = uiImage->customShaderPath;
                auto shaderIt = renderResources.mySpriteShaders.find(shaderID);
                if (shaderIt == renderResources.mySpriteShaders.end())
                {
                    auto shader = std::make_unique<Tga::SpriteShader>();
                    shader->Init("Shaders/Vertex/instanced_sprite_shader_VS", uiImage->customShaderPath.GetString());
                    shaderIt = renderResources.mySpriteShaders.emplace(shaderID, std::move(shader)).first;
                }

                imgComp->SetCustomShader(shaderIt->second.get());
                imgComp->SetShaderParam(uiImage->shaderParam0);
            }
        }

        if (uiButton)
        {
            auto btnComp = gameObject->AddComponent<UIButton_C>();
            btnComp->Setup(*uiTransform, *uiButton, { refWidth, refHeight });
            btnComp->Init();

            if (aStateStack)
            {
                const StateID targetState = uiButton->targetState;
                const SceneID targetScene = uiButton->targetScene;
                btnComp->SetOnClick([aStateStack, targetState, targetScene]()
                    {
                        if (targetState == StateID::Pop)
                        {
                            aStateStack->Pop();
                            return;
                        }
                        aStateStack->Push(targetState, targetScene);
                    });
            }
        }

        if (uiPanel)
        {
            auto panelComp = gameObject->AddComponent<UIPanel_C>();
            panelComp->Setup(*uiTransform, *uiPanel);
            panelComp->Init();
        }

        if (uiText)
        {
            auto textComp = gameObject->AddComponent<UIText_C>();
            textComp->Setup(*uiText, *uiTransform);
        }

        auto makeUIImage = [&](const Tga::StringId& aTexture,
            const Tga::Color& aColor, int aSortOffset,
            Tga::Vector2f aSize) -> std::shared_ptr<UIImage_C>
            {
                Tga::UIImageData imgData;
                imgData.texture = aTexture;
                imgData.color = aColor;
                Tga::UITransformData transformOverride = *uiTransform;
                transformOverride.size = aSize;
                auto img = gameObject->AddComponent<UIImage_C>();
                img->Setup(transformOverride, imgData);
                img->SetSortOrder(uiTransform->sortOrder + aSortOffset);
                return img;
            };

        if (uiSlider && uiTransform)
        {
            auto trackImg = makeUIImage(uiSlider->trackTexture, uiSlider->trackColor, 0, uiTransform->size);
            auto fillImg = makeUIImage(uiSlider->fillTexture, uiSlider->fillColor, 1, uiTransform->size);
            auto handleImg = makeUIImage(uiSlider->handleTexture, uiSlider->handleColor, 2, uiSlider->handleSize);

            auto sliderComp = gameObject->AddComponent<UISlider_C>();
            sliderComp->SetImages(trackImg, fillImg, handleImg);
            sliderComp->Setup(*uiTransform, *uiSlider, { refWidth, refHeight });
            sliderComp->Init();
        }

        if (uiToggle && uiTransform)
        {
            Tga::Vector2f ckSize = (uiToggle->checkmarkSize.x > 0.f && uiToggle->checkmarkSize.y > 0.f)
                ? uiToggle->checkmarkSize : uiTransform->size;

            auto bgImg = makeUIImage(uiToggle->backgroundOffTexture, uiToggle->backgroundOffColor, 0, uiTransform->size);
            auto ckImg = makeUIImage(uiToggle->checkmarkTexture, { 0.f, 0.f, 0.f, 0.f }, 1, ckSize);

            auto toggleComp = gameObject->AddComponent<UIToggle_C>();
            toggleComp->SetImages(bgImg, ckImg);
            toggleComp->Setup(*uiTransform, *uiToggle, { refWidth, refHeight });
            toggleComp->Init();
        }

        if (uiAnimationData && uiAnimationData->isAnimated)
        {
            auto animComp = gameObject->AddComponent<UIAnimator_C>();
            animComp->Setup(*uiAnimationData);

            for (auto& img : gameObject->GetComponents<UIImage_C>())
            {
                animComp->RegisterAnimatable(img.get());
            }

            if (auto text = gameObject->GetComponent<UIText_C>())
            {
                animComp->RegisterAnimatable(text.get());
            }
        }

        if (uiAudioData)
        {
            auto audioComp = gameObject->AddComponent<UIAudio_C>();
            audioComp->Setup(*uiAudioData);
        }

        if (uiBindingData)
        {
            auto bindingComp = gameObject->AddComponent<UIBinding_C>();
            bindingComp->Setup(*uiBindingData);
        }

        scene->AddElement(gameObject, id);
        objectsByName[StringRegistry::RegisterOrGetString(object->GetName())] = gameObject;
    }

    // Third pass — resolve parent relationships
    for (const auto& object : objects | std::views::values)
    {
        std::vector<ScenePropertyDefinition> properties;
        object->CalculateCombinedPropertySet(aDefinitionManager, properties);

        const UITransformData* uiTransform = nullptr;
        for (auto& property : properties)
        {
            if (property.type == GetPropertyType<CopyOnWriteWrapper<UITransformData>>())
            {
                uiTransform = &property.value.Get<CopyOnWriteWrapper<UITransformData>>()->Get();
            }
        }

        if (!uiTransform || uiTransform->parentName.IsEmpty())
        {
            continue;
        }

        auto child = objectsByName.find(StringRegistry::RegisterOrGetString(object->GetName()));
        auto parent = objectsByName.find(uiTransform->parentName);

        if (child == objectsByName.end() || parent == objectsByName.end())
        {
            continue;
        }

        if (child->second.get() == parent->second.get())
        {
            printf("ERROR: Object is its own parent!\n");
            continue;
        }

        // Add the parent to the child
        auto childRelationshipComp = child->second->GetComponent<UIRelationship_C>();
        if (!childRelationshipComp)
        {
            childRelationshipComp = child->second->AddComponent<UIRelationship_C>();
        }
        childRelationshipComp->SetParent(parent->second);

        // Add the child to the parent
        auto parentRelationshipComp = parent->second->GetComponent<UIRelationship_C>();
        if (!parentRelationshipComp)
        {
            parentRelationshipComp = parent->second->AddComponent<UIRelationship_C>();
        }
        parentRelationshipComp->AddChild(child->second);
    }

    return scene;
}