#pragma once
#include <tge/scene/ScenePropertyTypes.h>
class UIScene;
class UIImage_C;
namespace Tga
{
    class UIEditorContext;
    class UIAnimationEditor
    {
    public:
        void OpenForObject(uint32_t aSceneObjectId, UIScene* aLiveScene);
        void RestoreSnapshot();
        void SetLiveScene(UIScene* aLiveScene) { myLiveScene = aLiveScene; }
        void SetOnDirty(std::function<void()> aCallback) { myOnDirty = aCallback; }
        void Close();
        void Save();
        void Draw();
        bool IsOpen() const { return myIsOpen; }
    private:
        struct ObjectSnapshot
        {
            Tga::Vector3f   sceneObjectPosition;
            Tga::Vector3f   sceneObjectRotation;
            Tga::Vector3f   sceneObjectScale;
            Tga::Vector2f   position;
            Tga::Vector2f   size;
            Tga::Vector2f   scale;
            Tga::Color      color;
            float           rotation = 0.f;
            bool            valid = false;
        };

        void CaptureKeyframe();
        void DeleteKeyframe(int aKeyframeIndex);
        void SetKeyframeEase(int aKeyframeIndex, Tga::UIEaseType aEaseType);
        void RenameClip(Tga::StringId aOldName, Tga::StringId aNewName);
        void SetClipAnimateFlags(bool aPosition, bool aSize, bool aScale, bool aColor, bool aRotation, bool aShaderParams, bool aAnimateChildren, bool aAnimateSelf);
        void SetClipRelativePosition(bool aRelative);
        void SetClipRelativeRotation(bool aRelative);
        void AddClip(Tga::StringId aName, Tga::UIAnimationTrigger aTrigger = Tga::UIAnimationTrigger::None);
        void DeleteClip(Tga::StringId aClipName);
        void SetClipLoop(bool aLoop);
        void SetClipAnimateChildren(bool aAnimateChildren);
        void SetClipAnimateSelf(bool aAnimateSelf);

        // Returns a pointer to the selected clip inside myWorkingAnimData, or nullptr.
        Tga::UIAnimationClip* GetWorkingClip();

        std::function<void()> myOnDirty;
        ObjectSnapshot        mySnapshot;

        // Local working copy of the animation data. All edits mutate this directly.
        // Nothing touches the scene property store until Save() is called.
        Tga::UIAnimationData  myWorkingAnimData;

        // Cached source/override property pair, read once in OpenForObject.
        // Save() uses these to issue a single ChangePropertyOverridesCommand.
        Tga::SceneProperty    mySourceProperty;
        Tga::SceneProperty    myOverrideProperty;
        bool                  myHasValidProperty = false;

        // The current rest position for relative keyframe building.
        // Starts equal to mySnapshot.position at open, advances after each capture.
        Tga::Vector2f         myRestPosition = { 0.f, 0.f };
        float                 myRestRotation = 0.f;

        uint32_t              mySceneObjectId = 0;
        UIScene* myLiveScene = nullptr;
        Tga::StringId         mySelectedClip = {};
        int                   mySelectedKeyframeIndex = -1;
        float                 myCurrentTime = 0.f;
        float                 myScrubTime = 0.f;
        float                 myPlayTime = 0.f;
        bool                  myIsScrubbing = false;
        bool                  myIsOpen = false;
        bool                  myIsPlaying = false;
    };
}
