#pragma once
#include "RunTimeScene.h"

class GameScene;
class GameObject;

class UIScene : public RunTimeScene
{
public:
	UIScene()  = default;
	~UIScene() override = default;

	void Init(float aReferenceWidth, float aReferenceHeight);
	void OnEnter(SceneManager& aSceneManager, StateStack& aStateStack) override;
	void OnExit() override;
	void Update(float aDeltaTime) override;
	Tga::Scene LoadBackgroundScene() const;
	void ClearElements();

	void AddElement(const std::shared_ptr<GameObject>& aUIElement, uint32_t aSceneObjectId);

	const std::vector<std::shared_ptr<GameObject>>& GetElements() const { return myUIElements; }
	Tga::Vector3f GetElementWorldPosition(uint32_t aSceneObjectId) const;
	Tga::Vector2f GetRefRes() const { return myRefRes; }
	const std::unordered_map<uint32_t, std::shared_ptr<GameObject>>& GetGameObjectMap() const { return myGameObjectMap; }
	Tga::StringId GetBackgroundScenePath() const { return myBackgroundScenePath; }
	std::shared_ptr<RunTimeScene> GetBackgroundScene() const { return myBackgroundScene; }

	void SetBackgroundScenePath(Tga::StringId aSceneName);
	void SetBackgroundScene(const std::shared_ptr<RunTimeScene>& aScene) { myBackgroundScene = aScene; }


private:
	std::vector<std::shared_ptr<GameObject>> myUIElements;
	std::unordered_map<uint32_t, std::shared_ptr<GameObject>> myGameObjectMap;
	Tga::StringId myBackgroundScenePath;
	std::shared_ptr<RunTimeScene> myBackgroundScene;
	Tga::Vector2f myRefRes;
};
