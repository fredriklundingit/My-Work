#pragma once
#include "UIAnimationEditor.h"

#include <memory>
#include "../Game/source/Render/RenderData.h"
#include "Tools/Viewport/Viewport.h"

class EditorViewport;
class UIScene;
namespace NCE { struct UIRenderData; }
namespace Tga { class SceneCache; }

namespace Tga
{
    class UIEditorContext
    {
    public:
        void Init(EditorViewport& aViewport, SceneCache& aCache);
        static void Close();
        void Update(float aDeltaTime, SceneManager& aSceneManager);
        NCE::UIRenderData BuildRenderData() const;
        void ExecuteIdPass(const NCE::UIRenderData& aRenderData) const;

        void Reset() const;
        void ClearBackgroundScene() const;
        void TogglePreviewMode(SceneManager& aSceneManager);
        void OpenAnimationEditor(uint32_t aSceneObjectId);

        void MarkDirty() { myIsSceneDirty = true; }
        bool IsPreviewMode() const { return myIsPreviewMode; }

		std::shared_ptr<UIScene>& GetLiveScene() { return myLiveScene; }

    private:
        void RebuildLiveScene(SceneManager& aSceneManager);

        EditorViewport* myViewport = nullptr;
        Scene* myBackgroundScene = nullptr;
        Tga::SceneCache* myCache = nullptr;
        UIAnimationEditor   myAnimationEditor;
        std::shared_ptr<UIScene> myLiveScene;
		bool myIsSceneDirty = true;
        bool myIsPreviewMode = false;
    };
}