#pragma once
#include <memory>

class StateStack;
class RenderManager;

namespace Tga
{
	class UIViewportContext;
	class Scene;
    class SceneObjectDefinitionManager;
}

class UIScene;

namespace NCE
{
    class SceneBuilder
    {
    public:
        static std::shared_ptr<UIScene> BuildUIScene(Tga::Scene& aScene, Tga::SceneObjectDefinitionManager& aDefinitionManager, RenderManager& aRenderManager, StateStack* aStateStack = nullptr);
    };
}