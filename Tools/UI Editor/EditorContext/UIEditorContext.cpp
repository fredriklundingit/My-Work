#include "stdafx.h"
#include "UIEditorContext.h"
#include "../../../Game/source/SceneManagement/SceneBuilder.h"
#include "../../../Game/source/SceneManagement/SceneID.h"
#include "../../../Game/source/SceneManagement/UIScene.h"
#include "../../../Game/source/SceneManagement/GameScene.h"
#include <tge/graphics/GraphicsEngine.h>
#include <tge/engine.h>
#include <Editor.h>
#include <Scene/ActiveScene.h>
#include <Scene/SceneSelection.h>
#include <Tools/Viewport/Viewport.h>
#include <Render/EditorRenderCommandBuilder.h>
#include <p4/p4.h>
#include <tge/components/UI/UIButton_C.h>
#include <tge/components/UI/UIImage_C.h>
#include <tge/components/UI/UIPanel_C.h>
#include <tge/components/UI/UISlider_C.h>
#include <tge/components/UI/UIText_C.h>
#include <tge/components/UI/UIToggle_C.h>
#include <tge/drawers/SpriteDrawer.h>
#include <tge/util/StringCast.h>

using namespace Tga;

static UIEditorContext* locActiveContext = nullptr;

static void OnCommandAction(Tga::CommandManager::Action action)
{
    if (!locActiveContext)
    {
        return;
    }
    switch (action)
    {
    case Tga::CommandManager::Action::PostUndo:
    case Tga::CommandManager::Action::PostRedo:
        locActiveContext->MarkDirty();
        break;
    default:
        break;
    }
}

static Tga::CommandManager::CallbackRegistration locCommandCallback(OnCommandAction);

static uint32_t ComputeP4Status(const P4::FileInfo& info)
{
    if (info.action == P4::FileAction::None) return 0;
    if (strcmp(info.user, P4::MyUser()) == 0 &&
        strcmp(info.client, P4::MyClient()) == 0) return 1;
    if (strcmp(info.user, P4::MyUser()) == 0) return 2;
    return 3;
}

void UIEditorContext::Init(EditorViewport& aViewport, SceneCache& aCache)
{
    locActiveContext = this;
    myViewport = &aViewport;
    myCache = &aCache;
}

void UIEditorContext::Close()
{
    locActiveContext = nullptr;
}

void UIEditorContext::RebuildLiveScene(SceneManager& aSceneManager)
{
    printf("RebuildLiveScene called\n");
    Tga::Scene* activeScene = GetActiveScene();
    if (!activeScene)
    {
        return;
    }

    std::shared_ptr<RunTimeScene> existingBackground = myLiveScene ? myLiveScene->GetBackgroundScene() : nullptr;

    Tga::SceneObjectDefinitionManager& defManager = Tga::Editor::GetEditor()->GetSceneObjectDefinitionManager();
    Reset();
    myLiveScene = NCE::SceneBuilder::BuildUIScene(*activeScene, defManager, myViewport->GetRenderManager());

    if (!myLiveScene->GetBackgroundScenePath().IsEmpty())
    {
        if (existingBackground)
        {
            // Reuse the existing background scene — no reload needed
            myLiveScene->SetBackgroundScene(existingBackground);
        }
        else
        {
            aSceneManager.LoadScene(SceneID::UIMainMenuBackground, false);
            auto bgScene = aSceneManager.GetRunTimeScene(SceneID::UIMainMenuBackground);
            bgScene->SetupAsBackground();

			// Apply background scene light settings to the background GameScene itself, a workaround for now,
			// will be looking into changing how we handle light settings for background scenes in the future
            auto bgEngineScene = aSceneManager.GetEngineScene(SceneID::UIMainMenuBackground);
            LightPreviewSettings lightSettings = bgEngineScene->GetSettings().myLightSettings;
            Vector3f rotation = { lightSettings.directionalLightPitch, lightSettings.directionalLightYaw, 0.f };
            auto dirLight = std::make_shared<DirectionalLight>(Matrix4x4f::CreateFromRollPitchYaw(rotation), lightSettings.directionalLightColor, lightSettings.directionalLightColorMultiplier);
            dirLight->SetRotation(rotation);
            std::wstring cubeMap = string_cast<std::wstring>(Settings::ResolveGameAssetPath("assets/lights/cubemap/T_Cubemap.dds"));
            auto ambLight = std::make_shared<AmbientLight>(cubeMap, lightSettings.ambientColor, lightSettings.ambientColorMultiplier);

            auto bgGameScene = std::dynamic_pointer_cast<GameScene>(bgScene);
            bgGameScene->SetAmbientLight(ambLight);
            bgGameScene->SetMainDirectionalLight(dirLight);

            myLiveScene->SetBackgroundScene(bgScene);
        }
    }

    myViewport->GetUIContext().RecreateRenderTarget(myLiveScene->GetRefRes());
    if (myAnimationEditor.IsOpen())
    {
        myAnimationEditor.SetLiveScene(myLiveScene.get());
    }
}

void UIEditorContext::Update(float aDeltaTime, SceneManager& aSceneManager)
{
    if (myIsSceneDirty && !myIsPreviewMode)
    {
        RebuildLiveScene(aSceneManager);
        myIsSceneDirty = false;
    }

    if (!myLiveScene)
    {
        return;
    }

    myLiveScene->Update(aDeltaTime);
    myAnimationEditor.Draw();
}

NCE::UIRenderData UIEditorContext::BuildRenderData() const
{
    NCE::UIRenderData data;
    if (!myLiveScene)
    {
        return data;
    }

    data.camera = myLiveScene->GetActiveCamera().get();

    NCE::UIRenderData liveData = RenderManager::BuildUIRenderData(*myLiveScene);
    data.commands = std::move(liveData.commands);

    for (auto& [id, gameObject] : myLiveScene->GetGameObjectMap())
    {
        auto& info = P4::GetFileInfo(GetActiveScene()->GetObjectFilePath(id).GetString());
        uint32_t selId = SceneSelection::GetActiveSceneSelection()->Contains(id) ? id : 0;
        uint32_t p4Status = ComputeP4Status(info);

        auto makeIdCmd = [&](const Tga::SpriteSharedData* aShared,
            const Tga::Sprite3DInstanceData& aInst, float aSortKey)
            {
                NCE::RenderCommand idCmd = {};
                idCmd.type = NCE::RenderCommandType::Sprite;
                idCmd.spriteSharedData = const_cast<Tga::SpriteSharedData*>(aShared);
                idCmd.spriteInstance = aInst;
                idCmd.objectId = id;
                idCmd.selectionId = selId;
                idCmd.p4Status = p4Status;
                idCmd.blendState = Tga::BlendState::Disabled;
                idCmd.depthStencilState = Tga::DepthStencilState::Off;
                idCmd.spriteShaderOverride = myViewport->GetIdSpriteShaderPointer();
                idCmd.sortKey = aSortKey;
                data.idCommands.push_back(idCmd);
            };

        // All UIImage_C components — covers standalone images, buttons,
        // slider track/fill/handle, toggle background/checkmark
        auto images = gameObject->GetComponents<UIImage_C>();
        if (!images.empty())
        {
            for (auto& img : images)
            {
                makeIdCmd(&img->GetSharedData(), img->GetInstanceData(),
                    static_cast<float>(img->GetSortOrder()));
            }
            continue;
        }

		// Panel - looking into changing this into a pure container, also referencing the UI Imagene component instead of having its own data, but for now we need to support the existing UIPanel_C
        if (auto panel = gameObject->GetComponent<UIPanel_C>())
        {
            makeIdCmd(&panel->GetSharedData(), panel->GetInstanceData(),
                static_cast<float>(panel->GetSortOrder()));
            continue;
        }

        // Text
        if (auto text = gameObject->GetComponent<UIText_C>())
        {
            if (text->GetGlyphInstances().empty())
            {
                continue;
            }
            for (const auto& glyph : text->GetGlyphInstances())
            {
                makeIdCmd(&text->GetSharedData(), glyph,
                    static_cast<float>(text->GetSortOrder()));
            }
            continue;
        }
    }

    std::ranges::sort(data.commands,
        [](const NCE::RenderCommand& a, const NCE::RenderCommand& b)
        {
            return a.sortKey < b.sortKey;
        });

    std::ranges::sort(data.idCommands,
        [](const NCE::RenderCommand& a, const NCE::RenderCommand& b)
        {
            return a.sortKey < b.sortKey;
        });

    return data;
}

void UIEditorContext::ExecuteIdPass(const NCE::UIRenderData& aRenderData) const
{
    myViewport->SetupUIIdPass();
    auto& stateStack = Tga::Engine::GetInstance()->GetGraphicsEngine().GetGraphicsStateStack();

    stateStack.Push();
    stateStack.SetCamera(myViewport->GetUIContext().GetCamera());
    stateStack.SetBlendState(Tga::BlendState::Disabled);
    stateStack.SetDepthStencilState(Tga::DepthStencilState::Off);
    auto& spriteDrawer = Tga::Engine::GetInstance()->GetGraphicsEngine().GetSpriteDrawer();

    for (const auto& cmd : aRenderData.idCommands)
    {
        myViewport->SetObjectAndSelectionIdDirect(
            cmd.objectId, cmd.selectionId, cmd.p4Status);
        if (cmd.spriteShaderOverride)
        {
            Tga::SpriteSharedData overrideData = *cmd.spriteSharedData;
            overrideData.myCustomShader = cmd.spriteShaderOverride;
            Tga::SpriteBatchScope batch = spriteDrawer.BeginBatch(overrideData);
            batch.Draw(&cmd.spriteInstance, 1);
        }
    }
    stateStack.Pop();
}

void UIEditorContext::Reset() const
{
    if (myLiveScene)
    {
        myLiveScene->ClearElements();
    }
}

void UIEditorContext::ClearBackgroundScene() const
{
    if (myLiveScene)
    {
        myLiveScene->SetBackgroundScene(nullptr);
    }
}

void UIEditorContext::TogglePreviewMode(SceneManager& aSceneManager)
{
    myIsPreviewMode = !myIsPreviewMode;
    RebuildLiveScene(aSceneManager);
    myIsSceneDirty = false;
}

void UIEditorContext::OpenAnimationEditor(uint32_t aSceneObjectId)
{
    myAnimationEditor.OpenForObject(aSceneObjectId, myLiveScene.get());
    myAnimationEditor.SetOnDirty([this]()
        {
            MarkDirty();
        });
}