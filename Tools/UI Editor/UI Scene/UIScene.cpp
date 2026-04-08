#include "UIScene.h"

#include <tge/components/UI/UIAnimator_C.h>
#include <tge/components/UI/UIBinding_C.h>
#include <tge/components/UI/UIButton_C.h>
#include <tge/components/UI/UISlider_C.h>
#include <tge/components/UI/UIToggle_C.h>
#include <tge/scene/SceneSerialize.h>
#include <tge/ui/UIUtilities.h>

void UIScene::Init(float aReferenceWidth, float aReferenceHeight)
{
    myCamera = std::make_shared<Tga::Camera>();
    myCamera->InitUiCamera(Tga::Camera::ProjectionType::Ortographic, aReferenceWidth, aReferenceHeight);
    myCamera->GetTransform().SetPosition({ 0.f, 0.f, -1200.f });
    myRefRes = { aReferenceWidth, aReferenceHeight };
}

void UIScene::OnEnter(SceneManager& aSceneManager, StateStack& aStateStack)
{
    aSceneManager;
    aStateStack;

    for (auto& element : myUIElements)
    {
        if (element->GetComponent<UIButton_C>())
        {
            std::shared_ptr<UIButton_C> button = element->GetComponent<UIButton_C>();
            button->RegisterInput();
        }
        if (element->GetComponent<UISlider_C>())
        {
            std::shared_ptr<UISlider_C> slider = element->GetComponent<UISlider_C>();
            slider->RegisterInput();
        }
        if (element->GetComponent<UIToggle_C>())
        {
            std::shared_ptr<UIToggle_C> toggle = element->GetComponent<UIToggle_C>();
            toggle->RegisterInput();
        }
        if (element->GetComponent<UIBinding_C>())
        {
            std::shared_ptr<UIBinding_C> binding = element->GetComponent<UIBinding_C>();
            binding->Register();
        }
    }
}

void UIScene::OnExit()
{
    for (const auto& element : myUIElements)
    {
        if (element->GetComponent<UIButton_C>())
        {
            std::shared_ptr<UIButton_C> button = element->GetComponent<UIButton_C>();
            button->UnregisterInput();
        }
        if (element->GetComponent<UISlider_C>())
        {
            std::shared_ptr<UISlider_C> slider = element->GetComponent<UISlider_C>();
            slider->UnregisterInput();
        }
        if (element->GetComponent<UIToggle_C>())
        {
            std::shared_ptr<UIToggle_C> toggle = element->GetComponent<UIToggle_C>();
            toggle->UnregisterInput();
        }
        if (element->GetComponent<UIBinding_C>())
        {
			std::shared_ptr<UIBinding_C> binding = element->GetComponent<UIBinding_C>();
            binding->Unregister();
        }
    }
}

void UIScene::Update(float aDeltaTime)
{
	if (myBackgroundScene)
    {
        myBackgroundScene->Update(aDeltaTime);
    }

	for (auto& element : myUIElements)
    {
        element->Update(aDeltaTime);
    }
}

Tga::Scene UIScene::LoadBackgroundScene() const
{
	Tga::Scene backgroundScene;
    Tga::LoadScene(myBackgroundScenePath.GetString(), backgroundScene);

    return backgroundScene;
}

void UIScene::ClearElements()
{
    for (auto& element : myUIElements)
    {
	    if (element->GetComponent<UIButton_C>())
	    {
		    const std::shared_ptr<UIButton_C> button = element->GetComponent<UIButton_C>();
            button->UnregisterInput();
	    }
        if (element->GetComponent<UISlider_C>())
        {
            const std::shared_ptr<UISlider_C> slider = element->GetComponent<UISlider_C>();
            slider->UnregisterInput();
        }
        if (element->GetComponent<UIToggle_C>())
        {
            const std::shared_ptr<UIToggle_C> toggle = element->GetComponent<UIToggle_C>();
            toggle->UnregisterInput();
        }
    }

    myUIElements.clear();
}

void UIScene::AddElement(const std::shared_ptr<GameObject>& aUIElement, const uint32_t aSceneObjectId)
{
    myUIElements.push_back(aUIElement);
    myGameObjectMap[aSceneObjectId] = aUIElement;
}

Tga::Vector3f UIScene::GetElementWorldPosition(const uint32_t aSceneObjectId) const
{
    const auto it = myGameObjectMap.find(aSceneObjectId);
    if (it == myGameObjectMap.end())
    {
        return {};
    }

    return NCE::GetUIWorldPosition(it->second.get());
}

void UIScene::SetBackgroundScenePath(const Tga::StringId aSceneName)
{
    myBackgroundScenePath = aSceneName;
}

