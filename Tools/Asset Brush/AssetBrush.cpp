#include "stdafx.h"
#include "AssetBrush.h"

#include "Editor.h"
#include "../../../../Game/source/Utilities/RandomGenerator.h"
#include "Commands/AddSceneObjectsCommand.h"
#include "Commands/RemoveSceneObjectsCommand.h"
#include "Scene/ActiveScene.h"

#include <tge/drawers/DebugDrawer.h>
#include <tge/editor/CommandManager/CommandManager.h>
#include <tge/scene/Scene.h>

#include <algorithm>

void AssetBrush::Init(const Tga::Vector2i& aViewPortResolution, Tga::Camera* aCamera, Tga::SceneCache* aCache)
{

    myBrush.position = { 0.f, 0.f, 0.f };
    myBrush.size = 200.0f; 
    myBrush.strokeSpacing = 75.0f;  
    myBrush.opacity = 1.f;

    myBrush.useRandomOffset = true;
    myBrush.randomOffsetRadiusMin = 0.0f;
    myBrush.randomOffsetRadiusMax = myBrush.size * 0.7f;
    myBrush.opacity = 1.f;

    previewUpdateMode = PreviewUpdateMode::OnMove;
    myPreviewUpdateThreshold = 50.0f;
    mySpatialCellSize = myBrush.minimumSpacing;

    myCamera = aCamera;
    myCache = aCache;
    myTerrainMap.Init(aViewPortResolution);

    INFO_PRINT("AssetBrush initialized!");
}

void AssetBrush::InitNameCounters()
{
    myAssetNameCounters.clear();

    Tga::Scene* scene = Tga::GetActiveScene();
    for (const auto& [id, obj] : scene->GetSceneObjects())
    {
        const std::string name = obj->GetName();

		// Check our naming convetion, assets placed by the brush will be named like "AssetName_b#"
        const size_t separatorPos = name.rfind("_b");
        if (separatorPos == std::string::npos)
        {
            continue;
        }

        const std::string baseName = name.substr(0, separatorPos);
        std::string indexStr = name.substr(separatorPos + 2);

        if (indexStr.empty() || !std::all_of(indexStr.begin(), indexStr.end(), ::isdigit))
        {
            continue;
        }

        const int index = std::stoi(indexStr);
        int& counter = myAssetNameCounters[baseName];
        if (index >= counter)
        {
            counter = index + 1;
        }
    }
}

void AssetBrush::Update(bool isLeftMouseDown)
{
    HandleInput();

    if (!myIsActive || !myBrush.isValid)
    {
        myWasMouseDownLastFrame = false;
        return;
    }

    if (myBrush.mode == BrushMode::Paint)
    {
        const bool hasAssets      = !myAssetPalette.empty();
        if (!hasAssets)
        {
            myWasMouseDownLastFrame = false;
            return;
        }
    }

    // --- Hold and drag ---
    if (myPlacementMode == PlacementMode::HoldAndDrag)
    {
        if (isLeftMouseDown)
        {
            bool shouldAct = false;

            // First click - always act
            if (!myWasMouseDownLastFrame)
            {
                shouldAct = true;
            }
            // Holding - check distance from last action
            else
            {
                const float distanceFromLast = (myBrush.position - myLastPlacedPosition).LengthSqr();

                if (distanceFromLast >= FMath::Sq(myBrush.strokeSpacing))
                {
                    shouldAct = true;
                }
            }

            if (shouldAct)
            {
                if (myBrush.mode == BrushMode::Paint)
                {
                    PlaceObject();
                }
                else if (myBrush.mode == BrushMode::Erase)
                {
                    EraseObjects();
                }

                myLastPlacedPosition = myBrush.position;
            }
        }
    }
    // --- Single click ---
    else if (myPlacementMode == PlacementMode::SingleClick)
    {
        // Only act on mouse press, not hold
        if (isLeftMouseDown && !myWasMouseDownLastFrame)
        {
            if (myBrush.mode == BrushMode::Paint)
            {
                PlaceObject();
            }
            else if (myBrush.mode == BrushMode::Erase)
            {
                EraseObjects();
            }
        }
    }

    myWasMouseDownLastFrame = isLeftMouseDown;
}

void AssetBrush::UpdateCursorPosition(const Tga::Vector2f& aViewportMousePos)
{
    myViewportMousePos = aViewportMousePos;

    const int pixelX = static_cast<int>(aViewportMousePos.x);
    const int pixelY = static_cast<int>(aViewportMousePos.y);

    Tga::Vector3f worldPos = myTerrainMap.GetPositionAtViewportPixel(pixelX, pixelY);
    Tga::Vector3f worldNormal = myTerrainMap.GetNormalAtViewportPixel(pixelX, pixelY);

    if (worldPos.LengthSqr() > 0.01f)
    {
        // Auto generate pos/scale/rot if OnMove is active
        if (myShowPreview && previewUpdateMode == PreviewUpdateMode::OnMove)
        {
            float distanceMoved = (worldPos - myLastPreviewRegenPosition).Length();

            if (distanceMoved > myPreviewUpdateThreshold)
            {
                myPreviewNeedsRegeneration = true;
                myLastPreviewRegenPosition = worldPos;
            }
        }

        myBrush.position = worldPos;
        myBrush.normal = worldNormal;
        myBrush.isValid = true;
    }
    else
    {
        myBrush.isValid = false;
    }
}

bool AssetBrush::HandleInput()
{
    if (!myIsActive)
    {
        return false;
    }

    ImGuiIO& io = ImGui::GetIO();

    if (io.WantCaptureKeyboard)
    {
        return false;
    }

    if (io.KeyShift)
    {
        const float oldSize = myBrush.size;
        const float sizeChange = io.MouseWheel * 10.0f;
        myBrush.size += sizeChange;
        myBrush.size = FMath::Clamp(myBrush.size, 1.0f, MAX_BRUSH_SIZE);

        if (myBrush.useRandomOffset && myBrush.lockScatterToBrushSize)
        {
            const float minRatio = myBrush.randomOffsetRadiusMin / oldSize;
            const float maxRatio = myBrush.randomOffsetRadiusMax / oldSize;

            myBrush.randomOffsetRadiusMin = myBrush.size * minRatio;
            myBrush.randomOffsetRadiusMax = myBrush.size * maxRatio;

            myBrush.randomOffsetRadiusMin = FMath::Clamp(myBrush.randomOffsetRadiusMin, 0.0f, myBrush.size);
            myBrush.randomOffsetRadiusMax = FMath::Clamp(myBrush.randomOffsetRadiusMax, 0.0f, myBrush.size);
        }
        else if (myBrush.useRandomOffset)
        {
            if (myBrush.randomOffsetRadiusMax > myBrush.size)
            {
                myBrush.randomOffsetRadiusMax = myBrush.size;
            }

            if (myBrush.randomOffsetRadiusMin > myBrush.randomOffsetRadiusMax)
            {
                myBrush.randomOffsetRadiusMin = myBrush.randomOffsetRadiusMax;
            }

            if (oldSize != myBrush.size)
            {
                myPreviewNeedsRegeneration = true;
            }
        }
    }

    if (io.KeyCtrl)
    {
        const float rotationDelta = io.MouseWheel * 10.f;

        if (rotationDelta != 0.f)
        {
            ChangeRotationForPreviewObject(rotationDelta, RotationAxis::Y);
            return true;
        }
    }

    if (ImGui::IsKeyDown(ImGuiKey_X))
    {
        const float rotationDelta = io.MouseWheel * 10.f;

        if (rotationDelta != 0.f)
        {
            ChangeRotationForPreviewObject(rotationDelta, RotationAxis::X);
            return true;
        }
    }
    if (ImGui::IsKeyDown(ImGuiKey_Z))
    {
        const float rotationDelta = io.MouseWheel * 10.f;

        if (rotationDelta != 0.f)
        {
            ChangeRotationForPreviewObject(rotationDelta, RotationAxis::Z);
            return true;
        }
    }

    if (ImGui::IsKeyDown(ImGuiKey_C))
    {
        const float rotationDelta = io.MouseWheel * 0.05f;

        if (rotationDelta != 0.f)
        {
            ChangeScaleForPreviewObject(rotationDelta);
            return true;
        }
    }

    if (ImGui::IsKeyPressed(ImGuiKey_E))
    {
        myBrush.mode = (myBrush.mode == BrushMode::Paint) ? BrushMode::Erase : BrushMode::Paint;
        return true;
    }

    if (ImGui::IsKeyPressed(ImGuiKey_R))
    {
        myPreviewNeedsRegeneration = true;
        return true;
    }

    return false;
}

void AssetBrush::UpdatePreviewPositions()
{
    for (auto& preview : myCachedPreview)
    {
        if (!preview.sceneObject)
        {
            continue;
        }

        const Tga::Vector3f surfaceNormal = preview.currentTerrainNormal;
        Tga::Vector3f tangent, bitangent;
        GetSurfaceTangentFrame(surfaceNormal, tangent, bitangent);

        const Tga::Vector3f offset = (tangent * preview.cachedOffsetTangent.x) + (bitangent * preview.cachedOffsetTangent.y);
        const Tga::Vector3f targetWorldPos = myBrush.position + offset;

        Tga::Vector2i targetScreenPixel = WorldPositionToScreenPixel(targetWorldPos);

        if (targetScreenPixel.x < 0 || targetScreenPixel.y < 0)
        {
            preview.isValid = false;
            continue;
        }

        const Tga::Vector2i viewportSize = myTerrainMap.GetViewportSize();
        targetScreenPixel.x = FMath::Clamp(targetScreenPixel.x, 0, viewportSize.x - 1);
        targetScreenPixel.y = FMath::Clamp(targetScreenPixel.y, 0, viewportSize.y - 1);

        const Tga::Vector3f terrainPos = myTerrainMap.GetPositionAtViewportPixel(targetScreenPixel.x, targetScreenPixel.y);
        Tga::Vector3f newTerrainNormal = myTerrainMap.GetNormalAtViewportPixel(targetScreenPixel.x, targetScreenPixel.y);
        newTerrainNormal = GetSmoothedNormal(targetScreenPixel);

        if (terrainPos.LengthSqr() < 0.01f)
        {
            preview.isValid = false;
            continue;
        }

        preview.isValid = true;
        preview.sceneObject->GetTRS().translation = terrainPos;

        // Extract rotation relative to current stored terrain normal, and then save this as current
        const Tga::Quaternionf oldBase = Tga::Quaternionf::CreateFromUpDirection(preview.currentTerrainNormal);
        const Tga::Quaternionf newBase = Tga::Quaternionf::CreateFromUpDirection(newTerrainNormal);

        const Tga::Quaternionf relativeRotation = preview.cachedRotation * oldBase.GetConjugate();
        const Tga::Quaternionf adaptedRotation = relativeRotation * newBase;

        preview.cachedRotation = adaptedRotation;
        preview.currentTerrainNormal = newTerrainNormal;

        preview.sceneObject->GetTRS().rotation = adaptedRotation.GetYawPitchRoll();


        if (myAdjustPivot && preview.pivotOffset > 0.0f)
        {
            Tga::Vector3f up = preview.sceneObject->GetTransform().GetUp();
            up.Normalize();
            preview.sceneObject->GetTRS().translation = terrainPos + (up * preview.pivotOffset);
        }

        preview.sceneObject->GetTRS().scale = preview.cachedScale;
    }
}

std::vector<AssetBrush::PreviewObject> AssetBrush::GeneratePreviewObjects()
{
    if (!myShowPreview)
    {
        return {};
    }

    if (!myBrush.isValid || !myIsActive || myAssetPalette.empty())
    {
        myCachedPreview.clear();
        return myCachedPreview;
    }

    // Only regenerate if needed! So if R pressed or if user uses update on move
    if (myPreviewNeedsRegeneration)
    {
        myCachedPreview.clear();

        // Track the positions so we can check teh spacing between objects
        std::vector<Tga::Vector3f> previewBatchPositions;

        if (myPaletteMode == PaletteMode::Random)
        {
            for (int i = 0; i < myPlacementCount; i++)
            {
                std::vector<Tga::StringId> validAssets;
                for (const auto& asset : myAssetPalette)
                {
                    if (!asset.IsEmpty())
                    {
                        validAssets.push_back(asset);
                    }
                }

                if (!validAssets.empty())
                {
                    int randomIndex = rand() % validAssets.size();
                    PreviewObject preview = GenerateSinglePreviewObject(validAssets[randomIndex], previewBatchPositions);
                    if (preview.isValid)
                    {
                        myCachedPreview.push_back(preview);
                        previewBatchPositions.push_back(preview.sceneObject->GetTRS().translation);
                    }
                }
            }
        }
        else if (myPaletteMode == PaletteMode::Sequential)
        {
            std::vector<Tga::StringId> validAssets;
            for (const auto& asset : myAssetPalette)
            {
                if (!asset.IsEmpty())
                {
                    validAssets.push_back(asset);
                }
            }

            if (!validAssets.empty())
            {
                for (int i = 0; i < myPlacementCount; i++)
                {
                    int index = (mySequentialIndex + i) % validAssets.size();
                    PreviewObject preview = GenerateSinglePreviewObject(validAssets[index], previewBatchPositions);
                    if (preview.isValid)
                    {
                        myCachedPreview.push_back(preview);
                        previewBatchPositions.push_back(preview.sceneObject->GetTRS().translation);
                    }
                }
            }
        }

        myPreviewNeedsRegeneration = false;
    }

    UpdatePreviewPositions();

    return myCachedPreview;
}

AssetBrush::PreviewObject AssetBrush::GenerateSinglePreviewObject(Tga::StringId anAssetPath,const std::vector<Tga::Vector3f>& aBatchPositions) const
{
    PreviewObject preview;
    preview.isValid = false;
    preview.assetPath = anAssetPath;

    OffsetResult offsetResult = CalculateOffsetPosition();

    if (!offsetResult.valid || !IsSlopeValid(offsetResult.normal))
    {
        return preview;
    }

    Tga::Vector3f position = offsetResult.position;
    Tga::Vector2i screenPixel = WorldPositionToScreenPixel(position);

    if (screenPixel.x < 0 || screenPixel.y < 0)
    {
        preview.isValid = false;
        return preview;
    }

    if (myBrush.useMinimumSpacing)
    {
        bool tooClose = false;

        if (myBrush.checkOnlyCurrentBatch)
        {
            tooClose = IsPositionTooCloseInBatch(position, myBrush.minimumSpacing, aBatchPositions);
        }
        else
        {
            tooClose = IsPositionTooClose(position, myBrush.minimumSpacing);
            if (!tooClose)
            {
                tooClose = IsPositionTooCloseInBatch(position, myBrush.minimumSpacing, aBatchPositions);
            }
        }

        if (tooClose)
        {
            return preview;
        }
    }

    Tga::Vector3f offset3D = position - myBrush.position;
    Tga::Vector3f tangent, bitangent;
    GetSurfaceTangentFrame(myBrush.normal, tangent, bitangent);
    preview.cachedOffsetTangent = Tga::Vector2f(offset3D.Dot(tangent), offset3D.Dot(bitangent));

    preview.cachedRotation = CalculateRandomRotation(offsetResult.normal);
    preview.currentTerrainNormal = GetSmoothedNormal(screenPixel);
    preview.cachedScale = CalculateRandomScale();

    preview.sceneObject = CreateSceneObjectForAsset(
        anAssetPath,
        position,
        preview.cachedRotation,
        preview.cachedScale,
        preview.pivotOffset
    );

    preview.isValid = true;
    return preview;
}

bool AssetBrush::ShouldShowPreview() const
{
    if (myBrush.mode == BrushMode::Erase)
    {
        return false;
    }

    return myShowPreview && myBrush.isValid && myIsActive;
}

void AssetBrush::PlaceObject()
{
    if (myAssetPalette.empty())
        return;

    if (myShowPreview && !myCachedPreview.empty())
    {
        PlaceFromPreview();
        return;
    }

    // Performance sink allocating this each placement, TODO: Move these as members instead
    std::vector<Tga::Vector3f> currentBatchPositions;
    std::vector<std::shared_ptr<Tga::SceneObject>> objectsToPlace;

    if (myPaletteMode == PaletteMode::Random)
    {
        std::vector<Tga::StringId> validAssets;
        for (const auto& asset : myAssetPalette)
        {
            if (!asset.IsEmpty())
            {
                validAssets.push_back(asset);
            }
        }

        if (!validAssets.empty())
        {
            for (int i = 0; i < myPlacementCount; i++)
            {
                const int randomIndex = rand() % validAssets.size();
                auto object = PlaceObjectWithAsset(validAssets[randomIndex], currentBatchPositions);
                if (object)
                {
                    objectsToPlace.push_back(object);
                }
            }
        }
    }
    else if (myPaletteMode == PaletteMode::Sequential)
    {
        std::vector<Tga::StringId> validAssets;
        for (const auto& asset : myAssetPalette)
        {
            if (!asset.IsEmpty())
                validAssets.push_back(asset);
        }

        if (!validAssets.empty())
        {
            for (int i = 0; i < myPlacementCount; i++)
            {
                auto object = PlaceObjectWithAsset(validAssets[mySequentialIndex % validAssets.size()], currentBatchPositions);
                if (object)
                    objectsToPlace.push_back(object);

                mySequentialIndex++;
            }
        }
    }

    if (objectsToPlace.empty())
    {
        return;
    }

    for (auto& object : objectsToPlace)
    {
        std::string baseName = object->GetSceneObjectDefinitionName().GetString();
        int& counter = myAssetNameCounters[baseName];

        char buffer[512];
        sprintf_s(buffer, "%s_b%i", baseName.c_str(), counter);
        object->SetName(buffer);

        counter++;
    }

    // One command for the entire stroke
    std::shared_ptr<Tga::AddSceneObjectsCommand> command = std::make_shared<Tga::AddSceneObjectsCommand>();
    command->AddObjects(std::span<std::shared_ptr<Tga::SceneObject>>(objectsToPlace));
    Tga::CommandManager::DoCommand(command);

    for (const auto& placedPair : command->GetObjects())
    {
        uint32_t placedObjectId = placedPair.first;
        Tga::Vector3f position = objectsToPlace[&placedPair - &command->GetObjects()[0]]->GetTRS().translation;
        myPlacedObjects.emplace_back(placedObjectId, position);
        AddToSpatialGrid(position);
    }
}

std::shared_ptr<Tga::SceneObject> AssetBrush::PlaceObjectWithAsset(Tga::StringId aAssetPath, std::vector<Tga::Vector3f>& someCurrentBatchPositions) const
{
    constexpr int maxAttempts = 10;

    for (int attempt = 0; attempt < maxAttempts; attempt++)
    {
        const OffsetResult offsetResult = CalculateOffsetPosition();
        if (!offsetResult.valid)
        {
            continue;
        }

        const Tga::Vector3f position = offsetResult.position;
        const Tga::Vector3f surfaceNormal = offsetResult.normal;

        if (!IsSlopeValid(surfaceNormal))
        {
            continue;
        }

        if (myBrush.useMinimumSpacing)
        {
            if (myBrush.checkOnlyCurrentBatch)
            {
                if (IsPositionTooCloseInBatch(position, myBrush.minimumSpacing, someCurrentBatchPositions))
                    continue;
            }
            else
            {
                if (IsPositionTooClose(position, myBrush.minimumSpacing))
                    continue;
            }
        }

        someCurrentBatchPositions.push_back(position);

        Tga::Quaternionf finalRotation = CalculateRandomRotation(surfaceNormal);
        Tga::Vector3f rotationEuler = finalRotation.GetYawPitchRoll();
        Tga::Vector3f randomScale = CalculateRandomScale();

        auto object = std::make_shared<Tga::SceneObject>();

        std::filesystem::path assetFilePath(aAssetPath.GetString());
        Tga::StringId objectDefinitionName = Tga::StringRegistry::RegisterOrGetString(assetFilePath.stem().string());

        object->SetSceneObjectDefintionName(objectDefinitionName);
        object->GetTRS().translation = position;
        object->GetTRS().rotation = rotationEuler;
        object->GetTRS().scale = randomScale;

        if (myAdjustPivot)
        {
            // Only used for preview objects
            float zeroOffset = 0.f;
            CalculateNewPivot(object, zeroOffset);
        }

        return object;
    }

    return nullptr;
}

void AssetBrush::PlaceFromPreview()
{
    std::vector<std::shared_ptr<Tga::SceneObject>> objectsToPlace;

    for (const auto& preview : myCachedPreview)
    {
        if (!preview.isValid || !preview.sceneObject)
            continue;

        auto object = std::make_shared<Tga::SceneObject>(*preview.sceneObject);

        std::string baseName = preview.sceneObject->GetSceneObjectDefinitionName().GetString();
        int& counter = myAssetNameCounters[baseName];

        char buffer[512];
        sprintf_s(buffer, "%s_b%i", baseName.c_str(), counter);
        object->SetName(buffer);
        counter++;

        objectsToPlace.push_back(object);
    }

    if (objectsToPlace.empty())
        return;

    std::shared_ptr<Tga::AddSceneObjectsCommand> command = std::make_shared<Tga::AddSceneObjectsCommand>();
    command->AddObjects(std::span<std::shared_ptr<Tga::SceneObject>>(objectsToPlace));
    Tga::CommandManager::DoCommand(command);

    for (const auto& placedPair : command->GetObjects())
    {
        uint32_t placedObjectId = placedPair.first;
        Tga::Vector3f position = objectsToPlace[&placedPair - &command->GetObjects()[0]]->GetTRS().translation;
        myPlacedObjects.emplace_back(placedObjectId, position);
        AddToSpatialGrid(position);
    }

    myPreviewNeedsRegeneration = true;
}

void AssetBrush::EraseObjects()
{
    std::vector<uint32_t> objectsToDelete;

    for (const auto& [id, pos] : myPlacedObjects)
    {
        float distance = (pos - myBrush.position).Length();
        if (distance <= myBrush.size)
        {
            objectsToDelete.push_back(id);
        }
    }

    if (!objectsToDelete.empty())
    {
        std::shared_ptr<Tga::RemoveSceneObjectsCommand> command = std::make_shared<Tga::RemoveSceneObjectsCommand>();
        command->AddObjects(objectsToDelete);
        Tga::CommandManager::DoCommand(command);

        for (uint32_t id : objectsToDelete)
        {
            auto it = std::find_if(myPlacedObjects.begin(), myPlacedObjects.end(),
                [id](const std::pair<uint32_t, Tga::Vector3f>& pair) { return pair.first == id; });

            if (it != myPlacedObjects.end())
            {
                *it = myPlacedObjects.back();
                myPlacedObjects.pop_back();
            }
        }

        RebuildSpatialGrid();
    }
}

std::shared_ptr<Tga::SceneObject> AssetBrush::CreateSceneObjectForAsset(Tga::StringId anAssetPath,const Tga::Vector3f& aPosition,const Tga::Quaternionf& aRotation,const Tga::Vector3f& aScale, float& yOffset) const
{
    auto object = std::make_shared<Tga::SceneObject>();

    std::filesystem::path assetFilePath(anAssetPath.GetString());
    Tga::StringId objectDefinitionName = Tga::StringRegistry::RegisterOrGetString(assetFilePath.stem().string());
    object->SetSceneObjectDefintionName(objectDefinitionName);

    object->GetTRS().translation = aPosition;
    object->GetTRS().rotation = aRotation.GetYawPitchRoll();
    object->GetTRS().scale = aScale;


    if (myAdjustPivot)
    {
        CalculateNewPivot(object, yOffset);
    }

    return object;
}

void AssetBrush::ChangeScaleForPreviewObject(float aScaleFactor)
{
    if (myCachedPreview.empty())
    {
        return;
    }

    Tga::Vector3f scale(aScaleFactor, aScaleFactor, aScaleFactor);

    for (auto& preview : myCachedPreview)
    {
        if (!preview.isValid || !preview.sceneObject)
        {
            continue;
        }

        preview.cachedScale += scale;
        preview.sceneObject->GetTRS().scale = preview.cachedScale;
    }
}

void AssetBrush::ChangeRotationForPreviewObject(float aRotation, RotationAxis aRotationAxis)
{
	if (myCachedPreview.empty())
	{
	    return;
	}

	for (auto& preview : myCachedPreview)
	{
	    if (!preview.isValid || !preview.sceneObject)
	    {
	        continue;
	    }

	    Tga::Vector3f rotationAxis;

	    if (aRotationAxis == RotationAxis::SurfaceNormal || aRotationAxis == RotationAxis::Y)
	    {
	        rotationAxis = preview.cachedRotation.GetUp();
	    }
	    else if (aRotationAxis == RotationAxis::X)
	    {
	        rotationAxis = preview.cachedRotation.GetRight();
	    }
	    else // Z
	    {
	        rotationAxis = preview.cachedRotation.GetForward();
	    }

	    rotationAxis.Normalize();

	    // Multiply current rotation for the chosen axis with angle given from parameter
	    Tga::Quaternionf incrementalRotation(rotationAxis, aRotation);
	    preview.cachedRotation = preview.cachedRotation * incrementalRotation;
	    preview.cachedRotation.Normalize();

	    preview.sceneObject->GetTRS().rotation = preview.cachedRotation.GetYawPitchRoll();
	}
}

Tga::Quaternionf AssetBrush::CalculateRandomRotation(const Tga::Vector3f& aSurfaceNormal) const
{
    Tga::Quaternionf baseRotation = Tga::Quaternionf::CreateFromUpDirection(aSurfaceNormal);
    Tga::Quaternionf finalRotation = baseRotation;

    if (myBrush.useRandomRotation)
    {
        float randomYaw = RandomGenerator::GetFloat(myBrush.randomRotationMin, myBrush.randomRotationMax);
        Tga::Vector3f localUp = finalRotation.GetUp();
        Tga::Quaternionf yawRotation(localUp, randomYaw);
        finalRotation = baseRotation * yawRotation;
    }

    if (myBrush.useRandomPitch)
    {
        float randomPitch = RandomGenerator::GetFloat(myBrush.randomPitchMin, myBrush.randomPitchMax);
        Tga::Vector3f localRight = finalRotation.GetRight();
        Tga::Quaternionf pitchRotation(localRight, randomPitch);
        finalRotation = pitchRotation * finalRotation;
    }

    if (myBrush.useRandomRoll)
    {
        float randomRoll = RandomGenerator::GetFloat(myBrush.randomRollMin, myBrush.randomRollMax);
        Tga::Vector3f localForward = finalRotation.GetForward();
        Tga::Quaternionf rollRotation(localForward, randomRoll);
        finalRotation = rollRotation * finalRotation;
    }

    return finalRotation;
}

Tga::Vector3f AssetBrush::CalculateRandomScale() const
{
    if (!myBrush.useRandomScale)
    {
        return Tga::Vector3f(1.0f, 1.0f, 1.0f);
    }

    if (myBrush.uniformScale)
    {
        const float scale = RandomGenerator::GetFloat(myBrush.randomScaleMin, myBrush.randomScaleMax);
        return Tga::Vector3f(scale, scale, scale);
    }

    return Tga::Vector3f(
        RandomGenerator::GetFloat(myBrush.randomScaleMin, myBrush.randomScaleMax),
        RandomGenerator::GetFloat(myBrush.randomScaleMin, myBrush.randomScaleMax),
        RandomGenerator::GetFloat(myBrush.randomScaleMin, myBrush.randomScaleMax)
    );
}

Tga::Vector2i AssetBrush::WorldPositionToScreenPixel(const Tga::Vector3f& worldPos) const
{
    Tga::Vector2i pixelPos;
    Tga::Vector2i viewportSize = myTerrainMap.GetViewportSize();

    if (myCamera->GetPixelPosFromWorldPos(worldPos, pixelPos, viewportSize))
    {
        return pixelPos;
    }

    // return invalid pixel if failed
    return Tga::Vector2i(-1, -1);
}

// Not quite sure we need this if sampling vertex normals, but we'll keep this function in for now
Tga::Vector3f AssetBrush::GetSmoothedNormal(const Tga::Vector2i& aScreenPixel) const
{
    Tga::Vector3f centerNormal = myTerrainMap.GetNormalAtViewportPixel(aScreenPixel.x, aScreenPixel.y);

    if (!myUseNormalSmoothing)
    {
        return centerNormal;
    }
    // SampleRadius is 2 by default, 5x5 grid of pixels
    const int radius = myNormalSampleRadius;
    Tga::Vector3f normalSum = centerNormal;
    int sampleCount = 1;
    float maxAngleDifference = 0.0f;

    Tga::Vector2i viewportSize = myTerrainMap.GetViewportSize();

    for (int dy = -radius; dy <= radius; dy++)
    {
        for (int dx = -radius; dx <= radius; dx++)
        {
            if (dx == 0 && dy == 0) continue;

            int sampleX = aScreenPixel.x + dx;
            int sampleY = aScreenPixel.y + dy;

            if (sampleX >= 0 && sampleX < viewportSize.x &&
                sampleY >= 0 && sampleY < viewportSize.y)
            {
                const Tga::Vector3f sampleNormal = myTerrainMap.GetNormalAtViewportPixel(sampleX, sampleY);

                // Track max angle difference
                float dot = centerNormal.Dot(sampleNormal);
                dot = FMath::Clamp(dot, -1.0f, 1.0f);
                float angleDiff = acosf(dot) * FMath::RadToDeg;
                maxAngleDifference = FMath::Max(maxAngleDifference, angleDiff);

                normalSum += sampleNormal;
                sampleCount++;
            }
        }
    }

    // If the difference is below the threshold, we calculate an average from the normals and use that
    if (maxAngleDifference < myNormalSmoothingThreshold)
    {
        Tga::Vector3f averaged = normalSum / static_cast<float>(sampleCount);
        averaged.Normalize();
        return averaged;
    }

    return centerNormal;
}

void AssetBrush::GetSurfaceTangentFrame(const Tga::Vector3f& normal, Tga::Vector3f& outTangent, Tga::Vector3f& outBitangent)
{
    // Pick a reference vector that isn't parallel to the normal
    const Tga::Vector3f reference = (fabsf(normal.y) < 0.99f)
        ? Tga::Vector3f(0, 1, 0)
        : Tga::Vector3f(1, 0, 0);

    outTangent = reference.Cross(normal);
    outTangent.Normalize();
    outBitangent = normal.Cross(outTangent);
    outBitangent.Normalize();
}

uint64_t AssetBrush::GetSpatialKey(int cellX, int cellZ)
{
    return (static_cast<uint64_t>(static_cast<uint32_t>(cellX)) << 32)
        | (static_cast<uint64_t>(static_cast<uint32_t>(cellZ)));
}

void AssetBrush::AddToSpatialGrid(const Tga::Vector3f& position)
{
    const int cellX = static_cast<int>(floorf(position.x / mySpatialCellSize));
    const int cellY = static_cast<int>(floorf(position.y / mySpatialCellSize));
    const int cellZ = static_cast<int>(floorf(position.z / mySpatialCellSize));
    mySpatialGrid[{cellX, cellY, cellZ}].push_back(position);
}

void AssetBrush::RebuildSpatialGrid()
{
    mySpatialGrid.clear();
    for (const auto& [id, pos] : myPlacedObjects)
    {
        AddToSpatialGrid(pos);
    }
}

AssetBrush::OffsetResult AssetBrush::CalculateOffsetPosition() const
{
    OffsetResult result;
    result.position = myBrush.position;
    result.normal = myBrush.normal;
    result.valid = true;

    if (!myBrush.useRandomOffset)
    {
        return result;
    }

    const float angle = RandomGenerator::GetAngle();
    float distance = RandomGenerator::GetFloat(myBrush.randomOffsetRadiusMin, myBrush.randomOffsetRadiusMax);
    distance = FMath::Min(distance, myBrush.size);

    Tga::Vector3f tangent;
    Tga::Vector3f bitangent;
    GetSurfaceTangentFrame(myBrush.normal, tangent, bitangent);
    const Tga::Vector3f offset = (tangent * cosf(angle) + bitangent * sinf(angle)) * distance;

    const Tga::Vector3f targetWorldPos = myBrush.position + offset;
    Tga::Vector2i targetScreenPixel = WorldPositionToScreenPixel(targetWorldPos);

    if (targetScreenPixel.x < 0 || targetScreenPixel.y < 0)
    {
        result.valid = false;
        return result;
    }

    const Tga::Vector2i viewportSize = myTerrainMap.GetViewportSize();
    targetScreenPixel.x = FMath::Clamp(targetScreenPixel.x, 0, viewportSize.x - 1);
    targetScreenPixel.y = FMath::Clamp(targetScreenPixel.y, 0, viewportSize.y - 1);

    const Tga::Vector3f newTerrainPos = myTerrainMap.GetPositionAtViewportPixel(targetScreenPixel.x, targetScreenPixel.y);
    const Tga::Vector3f newTerrainNormal = myTerrainMap.GetNormalAtViewportPixel(targetScreenPixel.x, targetScreenPixel.y);

    if (newTerrainPos.LengthSqr() < 0.01f)
    {
        result.valid = false;
        return result;
    }

    result.position = newTerrainPos;
    result.normal = newTerrainNormal;
    return result;
}

void AssetBrush::CalculateNewPivot(std::shared_ptr<Tga::SceneObject> anObject, float& aPreviewOffset) const
{
    Tga::SceneObjectDefinitionManager& defManager = Tga::Editor::GetEditor()->GetSceneObjectDefinitionManager();

    std::vector<Tga::ScenePropertyDefinition> properties;
    anObject->CalculateCombinedPropertySet(defManager, properties, nullptr);

    for (auto& property : properties)
    {
        if (property.type == Tga::GetPropertyType<Tga::CopyOnWriteWrapper<Tga::SceneModel>>())
        {
            const Tga::SceneModel& sceneModel = property.value.Get<Tga::CopyOnWriteWrapper<Tga::SceneModel>>()->Get();

            const std::shared_ptr<Tga::Model> model = myCache->GetModelUsingCache(sceneModel.path);
            if (model)
            {
                Tga::BoxSphereBounds bounds = model->GetMeshData(0).Bounds;

                const float yExtent = std::abs(bounds.BoxExtents.y);
                const float centerY = std::abs(bounds.Center.y);

                if (yExtent != centerY)
                {
                    const float dif = yExtent + centerY;

                    Tga::Vector3f up = anObject->GetTransform().GetUp();
                    up.Normalize();

                    anObject->GetTRS().translation += up * dif;
                    aPreviewOffset = dif;
                }
            }

            break;
        }
    }
}

bool AssetBrush::IsPositionTooClose(const Tga::Vector3f& aNewPos, float aMinDistance) const
{
    const int cellX = static_cast<int>(floorf(aNewPos.x / mySpatialCellSize));
    const int cellY = static_cast<int>(floorf(aNewPos.y / mySpatialCellSize));
    const int cellZ = static_cast<int>(floorf(aNewPos.z / mySpatialCellSize));

    for (int dx = -1; dx <= 1; dx++)
    {
        for (int dy = -1; dy <= 1; dy++)
        {
            for (int dz = -1; dz <= 1; dz++)
            {
                auto it = mySpatialGrid.find({ cellX + dx, cellY + dy, cellZ + dz });
                if (it == mySpatialGrid.end())
                {
                    continue;
                }

                for (const Tga::Vector3f& pos : it->second)
                {
                    if ((pos - aNewPos).LengthSqr() < FMath::Sq(aMinDistance))
                    {
                        return true;
                    }
                }
            }
        }
    }

    return false;
}

bool AssetBrush::IsPositionTooCloseInBatch(const Tga::Vector3f& aNewPos, float aMinDistance, const std::vector<Tga::Vector3f>& someBatchPositions)
{
    // Check against all objects in the current placement batch, does not check against other batches placed by brush this session
    for (const auto& pos : someBatchPositions)
    {
        const float distance = (pos - aNewPos).LengthSqr();

        if (distance < FMath::Sq(aMinDistance))
        {
            return true;
        }
    }

    return false;
}

bool AssetBrush::IsSlopeValid(const Tga::Vector3f& aNormal) const
{
    if (!myBrush.useSlopeFilter)
    {
        return true;
    }

    // Calculate slope angle from normal
    const float normalY = std::abs(aNormal.y);

    const float slopeDegrees = acosf(std::clamp(normalY, 0.0f, 1.0f)) * (180.0f / FMath::Pi);

    if (slopeDegrees < myBrush.minSlope || slopeDegrees > myBrush.maxSlope)
    {
        return false;
    }

    return true;
}

void AssetBrush::RenderBrush()
{
    if (!myIsActive || !myBrush.isValid)
    {
        return;
    }

    auto& debugDrawer = Tga::Engine::GetInstance()->GetDebugDrawer();

    const Tga::Quaternionf rotation = Tga::Quaternionf::CreateFromNormal(myBrush.normal);
    const Tga::Matrix3x3f circleRotation = Tga::Matrix3x3f::CreateFromRotation(rotation);

    Tga::Color circleColor;

    bool slopeValid = IsSlopeValid(myBrush.normal);

    if (myBrush.mode == BrushMode::Paint)
    {
        if (slopeValid)
        {
            circleColor = Tga::Color(0.0f, 1.0f, 0.0f, 1.0f);
        }
        else
        {
            circleColor = Tga::Color(1.0f, 0.5f, 0.0f, 1.0f);
        }
    }
    else
    {
        circleColor = Tga::Color(1.0f, 0.0f, 0.0f, 1.0f);
    }

    debugDrawer.DrawCircle(myBrush.position, circleRotation, myBrush.size, circleColor);

    if (myBrush.useRandomOffset && myBrush.randomOffsetRadiusMax > 0.0f)
    {
        Tga::Color innerColor = circleColor;
        innerColor.myA = 0.5f;
        debugDrawer.DrawCircle(myBrush.position, circleRotation, myBrush.randomOffsetRadiusMax, innerColor);
    }

    const Tga::Vector3f normalEnd = myBrush.position + myBrush.normal * 200.0f;
    debugDrawer.DrawLine(myBrush.position, normalEnd, Tga::Color(0.0f, 0.0f, 1.0f, 0.5f));
}

void AssetBrush::RenderImgui()
{
	if (!myIsActive)
	{
        return;
	}

	RenderImGuiHeader();
	RenderImGuiBrushSettings();

	if (myBrush.mode == BrushMode::Paint)
	{
		RenderImGuiAssetPalette();
		RenderImGuiPositionScatter(); 
		RenderImGuiRandomization();
		RenderImGuiObjectSpacing();
		RenderImGuiSlopeFilter();
	}

	RenderImGuiCursorInfo();
}

void AssetBrush::RenderImGuiHeader()
{
    if (ImGui::Button("Controls"))
    {
        ImGui::OpenPopup("shortcuts_popup");
    }

    if (ImGui::BeginPopup("shortcuts_popup"))
    {
        ImGui::Text("Keyboard Shortcuts:");
        ImGui::Separator();
        ImGui::Text("E - Toggle Paint/Erase");
        ImGui::Text("R - Generate New Randomization");
        ImGui::Text("Shift + Scroll - Adjust Brush Size");
        ImGui::Text("Ctrl + Scroll - Rotate Objects Around Normal");
        ImGui::Text("Z + Scroll - Tilt Objects Forward/Backward");
        ImGui::Text("X + Scroll - Tilt Objects Left/Right");
        ImGui::Text("C + Scroll - Adjust Object Scale");
        ImGui::EndPopup();
    }

    if (myBrush.mode == BrushMode::Paint)
    {
        ImGui::SameLine();
        ImGui::Checkbox("Show Preview", &myShowPreview);
        if (ImGui::IsItemHovered())
        {
            ImGui::SetTooltip("Show ghost objects where they will be placed");
        }

        ImGui::SameLine();
        ImGui::Checkbox("Adjust Pivot", &myAdjustPivot);
        if (ImGui::IsItemHovered())
        {
            ImGui::SetTooltip("Adjust the Y placement for objects which would clip through ground");
        }

        if (myShowPreview)
        {
            ImGui::Indent();

            const char* modes[] = { "Manual (R key only)", "Auto Update on Move" };
            int currentMode = static_cast<int>(previewUpdateMode);

            ImGui::Text("Update:");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
            if (ImGui::Combo("##previewmode", &currentMode, modes, 2))
            {
                previewUpdateMode = static_cast<PreviewUpdateMode>(currentMode);

                // Reset position tracker when switching modes
                myLastPreviewRegenPosition = myBrush.position;
            }

            // Show threshold slider only in Auto mode
            if (previewUpdateMode == PreviewUpdateMode::OnMove)
            {
                ImGui::Text("Distance:");
                ImGui::SameLine();
                ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
                ImGui::SliderFloat("##threshold", &myPreviewUpdateThreshold, 10.0f, 200.0f, "%.0f");
                if (ImGui::IsItemHovered())
                {
                    ImGui::SetTooltip("Preview updates when cursor moves this distance");
                }
            }

            ImGui::Unindent();
        }
    }

    ImGui::Separator();
    ImGui::Text("Mode:");

    if (ImGui::RadioButton("Paint", myBrush.mode == BrushMode::Paint))
    {
        myBrush.mode = BrushMode::Paint;
    }

    ImGui::SameLine();

    if (ImGui::RadioButton("Erase", myBrush.mode == BrushMode::Erase))
    {
        myBrush.mode = BrushMode::Erase;
    }

    if (myBrush.mode == BrushMode::Paint)
    {
        ImGui::SameLine();
        ImGui::Text("|");
        ImGui::SameLine();

        if (ImGui::RadioButton("Hold & Drag", myPlacementMode == PlacementMode::HoldAndDrag))
        {
            myPlacementMode = PlacementMode::HoldAndDrag;
        }

        ImGui::SameLine();

        if (ImGui::RadioButton("Click", myPlacementMode == PlacementMode::SingleClick))
        {
            myPlacementMode = PlacementMode::SingleClick;
        }
    }

    if (myBrush.mode == BrushMode::Erase)
    {
        ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.0f, 1.0f),
            "Only removes painted objects (%d)", myPlacedObjects.size());
    }

    ImGui::Separator();
}

void AssetBrush::RenderImGuiBrushSettings()
{
    ImGui::Text("Brush Settings:");

    float oldSize = myBrush.size;

    ImGui::Text("Size:");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
    ImGui::SliderFloat("##brushsize", &myBrush.size, 1.0f, MAX_BRUSH_SIZE, "%.0f");

    // Auto adjust scatter if changed
    if (oldSize != myBrush.size && myBrush.useRandomOffset && myBrush.lockScatterToBrushSize)
    {
        // Calculate ratio to maintain
        float minRatio = myBrush.randomOffsetRadiusMin / oldSize;
        float maxRatio = myBrush.randomOffsetRadiusMax / oldSize;

        // Apply same ratio to new size
        myBrush.randomOffsetRadiusMin = myBrush.size * minRatio;
        myBrush.randomOffsetRadiusMax = myBrush.size * maxRatio;

        // Clamp to valid range
        myBrush.randomOffsetRadiusMin = FMath::Clamp(myBrush.randomOffsetRadiusMin, 0.0f, myBrush.size);
        myBrush.randomOffsetRadiusMax = FMath::Clamp(myBrush.randomOffsetRadiusMax, 0.0f, myBrush.size);
    }

    if (myPlacementMode == PlacementMode::HoldAndDrag)
    {
        ImGui::Text("Spacing:");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
        ImGui::SliderFloat("##strokespacing", &myBrush.strokeSpacing, 0.5f, MAX_BRUSH_SIZE, "%.0f");
        if (ImGui::IsItemHovered())
        {
            ImGui::SetTooltip("Distance between brush strokes when dragging");
        }
    }

    ImGui::Checkbox("Smooth Flat Surfaces", &myUseNormalSmoothing);
    if (ImGui::IsItemHovered())
    {
        ImGui::SetTooltip("Ignore tiny surface variations on near-flat terrain");
    }

    if (myUseNormalSmoothing)
    {
        ImGui::Indent();

        ImGui::Text("Threshold:");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
        ImGui::SliderFloat("##smooththreshold", &myNormalSmoothingThreshold, 0.0f, 90.0f, "%.1f");
        if (ImGui::IsItemHovered())
        {
            ImGui::SetTooltip("Surfaces flatter than this angle use pure vertical alignment");
        }

        ImGui::Text("Sample Radius:");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
        ImGui::SliderInt("##sampleradius", &myNormalSampleRadius, 1, 5, "%d px");
        if (ImGui::IsItemHovered())
        {
            int gridSize = (myNormalSampleRadius * 2 + 1);
            int sampleCount = gridSize * gridSize;
            ImGui::SetTooltip("Sample area size\n%dx%d grid = %d samples", gridSize, gridSize, sampleCount);
        }

        ImGui::Unindent();
    }

    ImGui::Separator();
}

void AssetBrush::RenderImGuiAssetPalette()
{
    ImVec4 headerColor = ImVec4(0.2f, 0.6f, 0.9f, 1.0f);
    ImGui::PushStyleColor(ImGuiCol_Header, headerColor);
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(0.3f, 0.7f, 1.0f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImVec4(0.15f, 0.55f, 0.85f, 1.0f));

    bool isOpen = ImGui::CollapsingHeader("ASSET PALETTE");

    ImGui::PopStyleColor(3);

    if (!isOpen)
    {
        return;
    }

    // ***** PALETTE MODE *****
    ImGui::Text("Pattern:");

    ImGui::SameLine();

    if (ImGui::RadioButton("Random", myPaletteMode == PaletteMode::Random))
    {
        myPaletteMode = PaletteMode::Random;
    }
    if (ImGui::IsItemHovered())
    {
        ImGui::SetTooltip("Pick random asset each placement");
    }

    ImGui::SameLine();

    if (ImGui::RadioButton("Sequential", myPaletteMode == PaletteMode::Sequential))
    {
        myPaletteMode = PaletteMode::Sequential;
        mySequentialIndex = 0;
    }
    if (ImGui::IsItemHovered())
    {
        ImGui::SetTooltip("Cycle through palette in order");
    }

    ImGui::Spacing();

    // ***** PLACEMENT COUNT *****
    ImGui::Text("Count:");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
    ImGui::SliderInt("##count", &myPlacementCount, 1, 20);
    if (ImGui::IsItemHovered())
    {
        ImGui::SetTooltip("Objects to place per click");
    }

    ImGui::Spacing();
    ImGui::Separator();

    int validCount = 0;
    for (const auto& asset : myAssetPalette)
    {
        if (!asset.IsEmpty())
        {
            validCount++;
        }
    }

    ImGui::Text("Assets (%d):", validCount);

    ImVec2 listSize(0, ImGui::GetTextLineHeightWithSpacing() * 3);

    if (ImGui::BeginChild("AssetListFrame", listSize, true, ImGuiWindowFlags_HorizontalScrollbar))
    {
        int itemToDelete = -1;

        for (int i = 0; i < myAssetPalette.size(); i++)
        {
            ImGui::PushID(i);

            bool isSelected = (i == mySelectedPaletteIndex);
            const char* displayName = myAssetPalette[i].IsEmpty()
                ? "[ Empty Slot ]"
                : myAssetPalette[i].GetString();

            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.8f, 0.2f, 0.2f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(1.0f, 0.3f, 0.3f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.7f, 0.1f, 0.1f, 1.0f));

            if (ImGui::SmallButton("X"))
            {
                itemToDelete = i;
            }

            ImGui::PopStyleColor(3);

            ImGui::SameLine();

            if (ImGui::Selectable(displayName, isSelected, ImGuiSelectableFlags_AllowDoubleClick))
            {
                mySelectedPaletteIndex = i;
            }

            if (ImGui::BeginDragDropTarget())
            {
                if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(".tgo"))
                {
                    const char* dropped = static_cast<const char*>(payload->Data);
                    myAssetPalette[i] = Tga::StringRegistry::RegisterOrGetString(dropped);
                }
                ImGui::EndDragDropTarget();
            }

            ImGui::PopID();
        }

        if (itemToDelete >= 0)
        {
            myAssetPalette.erase(myAssetPalette.begin() + itemToDelete);

            if (mySelectedPaletteIndex == itemToDelete)
            {
                mySelectedPaletteIndex = -1;
            }
            else if (mySelectedPaletteIndex > itemToDelete)
            {
                mySelectedPaletteIndex--;
            }
        }
    }
    ImGui::EndChild();

    ImGui::Spacing();

    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.7f, 0.3f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.3f, 0.8f, 0.4f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.15f, 0.6f, 0.25f, 1.0f));

    if (ImGui::Button("+ Add Asset Slot", ImVec2(-1, 0)))
    {
        myAssetPalette.push_back({});
        mySelectedPaletteIndex = static_cast<int>(myAssetPalette.size()) - 1;
    }

    ImGui::PopStyleColor(3);

    ImGui::Spacing();

    if (ImGui::Button("Clear All", ImVec2(-1, 0)))
    {
        myAssetPalette.clear();
        mySelectedPaletteIndex = -1;
    }

    ImGui::Separator();
}

void AssetBrush::RenderImGuiPositionScatter()
{
    if (!ImGui::CollapsingHeader("Position Scatter"))
    {
        return;
    }

    ImGui::Checkbox("Enable Scatter", &myBrush.useRandomOffset);
    if (ImGui::IsItemHovered())
    {
        ImGui::SetTooltip("Spread objects randomly within brush area");
    }

    if (!myBrush.useRandomOffset)
    {
        return;
    }

    ImGui::Indent();

    // ***** LOCK CHECKBOX *****
    ImGui::Checkbox("Lock to Brush Size", &myBrush.lockScatterToBrushSize);
    if (ImGui::IsItemHovered())
    {
        ImGui::SetTooltip("Automatically adjust scatter radius when brush size changes");
    }

    ImGui::Spacing();

    if (myBrush.lockScatterToBrushSize)
    {
        float minPercent = (myBrush.size > 0.0f) ? (myBrush.randomOffsetRadiusMin / myBrush.size) * 100.0f : 0.0f;
        float maxPercent = (myBrush.size > 0.0f) ? (myBrush.randomOffsetRadiusMax / myBrush.size) * 100.0f : 0.0f;

        ImGui::Text("Min:");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
        if (ImGui::SliderFloat("##minpercent", &minPercent, 0.0f, 100.0f, "%.0f%%"))
        {
            myBrush.randomOffsetRadiusMin = (minPercent / 100.0f) * myBrush.size;
        }

        ImGui::Text("Max:");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
        if (ImGui::SliderFloat("##maxpercent", &maxPercent, 0.0f, 100.0f, "%.0f%%"))
        {
            myBrush.randomOffsetRadiusMax = (maxPercent / 100.0f) * myBrush.size;
        }
    }
    else
    {
        ImGui::Text("Min:");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
        ImGui::SliderFloat("##minradius", &myBrush.randomOffsetRadiusMin, 0.0f, myBrush.size, "%.0f");

        ImGui::Text("Max:");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
        ImGui::SliderFloat("##maxradius", &myBrush.randomOffsetRadiusMax, 0.0f, myBrush.size, "%.0f");
    }

    if (myBrush.randomOffsetRadiusMin > myBrush.randomOffsetRadiusMax)
    {
        ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.0f, 1.0f), "Warning: Min > Max");
    }

    ImGui::Unindent();
}

void AssetBrush::RenderImGuiRandomization()
{
    if (!ImGui::CollapsingHeader("Randomization"))
    {
        return;
    }

    RenderImGuiRotationControls();
    RenderImGuiScaleControls();
}

void AssetBrush::RenderImGuiRotationControls()
{
    // ***** YAW *****
    ImGui::Checkbox("Random Yaw", &myBrush.useRandomRotation);
    if (ImGui::IsItemHovered())
    {
        ImGui::SetTooltip("Rotate around surface normal");
    }

    if (myBrush.useRandomRotation)
    {
        ImGui::Indent();

        ImGui::Text("Min:");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
        ImGui::SliderFloat("##minyaw", &myBrush.randomRotationMin, 0.0f, 360.0f, "%.0f");

        ImGui::Text("Max:");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
        ImGui::SliderFloat("##maxyaw", &myBrush.randomRotationMax, 0.0f, 360.0f, "%.0f");

        if (ImGui::Button("Full 360"))
        {
            myBrush.randomRotationMin = 0.0f;
            myBrush.randomRotationMax = 360.0f;
        }

        ImGui::Unindent();
    }

    ImGui::Spacing();

    // ***** PITCH *****
    ImGui::Checkbox("Random Pitch", &myBrush.useRandomPitch);
    if (ImGui::IsItemHovered())
    {
        ImGui::SetTooltip("Tilt forward/backward");
    }

    if (myBrush.useRandomPitch)
    {
        ImGui::Indent();

        ImGui::Text("Min:");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
        ImGui::SliderFloat("##minpitch", &myBrush.randomPitchMin, -45.0f, 45.0f, "%.0f");

        ImGui::Text("Max:");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
        ImGui::SliderFloat("##maxpitch", &myBrush.randomPitchMax, -45.0f, 45.0f, "%.0f");

        ImGui::Unindent();
    }

    ImGui::Spacing();

    // ***** ROLL *****
    ImGui::Checkbox("Random Roll", &myBrush.useRandomRoll);
    if (ImGui::IsItemHovered())
    {
        ImGui::SetTooltip("Tilt left/right");
    }

    if (myBrush.useRandomRoll)
    {
        ImGui::Indent();

        ImGui::Text("Min:");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
        ImGui::SliderFloat("##minroll", &myBrush.randomRollMin, -45.0f, 45.0f, "%.0f");

        ImGui::Text("Max:");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
        ImGui::SliderFloat("##maxroll", &myBrush.randomRollMax, -45.0f, 45.0f, "%.0f");

        ImGui::Unindent();
    }

    ImGui::Spacing();
    ImGui::Separator();
}

void AssetBrush::RenderImGuiScaleControls()
{
    ImGui::Checkbox("Random Scale", &myBrush.useRandomScale);
    if (ImGui::IsItemHovered())
    {
        ImGui::SetTooltip("Vary object size");
    }

    if (!myBrush.useRandomScale)
    {
        return;
    }

    ImGui::Indent();

    ImGui::Checkbox("Uniform", &myBrush.uniformScale);
    if (ImGui::IsItemHovered())
    {
        ImGui::SetTooltip("Scale all axes equally");
    }

    ImGui::Text("Min:");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
    ImGui::SliderFloat("##minscale", &myBrush.randomScaleMin, 0.1f, 2.0f, "%.2f");

    ImGui::Text("Max:");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
    ImGui::SliderFloat("##maxscale", &myBrush.randomScaleMax, 0.1f, 2.0f, "%.2f");

    ImGui::Unindent();
}

void AssetBrush::RenderImGuiObjectSpacing()
{
    if (!ImGui::CollapsingHeader("Object Spacing"))
    {
        return;
    }

    ImGui::Checkbox("Enforce Min Distance", &myBrush.useMinimumSpacing);
    if (ImGui::IsItemHovered())
    {
        ImGui::SetTooltip("Prevent objects from being too close");
    }

    if (!myBrush.useMinimumSpacing)
    {
        return;
    }

    ImGui::Indent();

    ImGui::Text("Distance:");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);

    float oldSpacing = myBrush.minimumSpacing;
    ImGui::SliderFloat("##mindist", &myBrush.minimumSpacing, 1.0f, MAX_BRUSH_SIZE, "%.0f");

    if (oldSpacing != myBrush.minimumSpacing)
    {
        mySpatialCellSize = myBrush.minimumSpacing;
        RebuildSpatialGrid();
    }

    ImGui::Spacing();

    // Mode
    if (ImGui::RadioButton("Batch Only", myBrush.checkOnlyCurrentBatch))
    {
        myBrush.checkOnlyCurrentBatch = true;
    }
    if (ImGui::IsItemHovered())
    {
        ImGui::SetTooltip("Space objects within each stroke. Does not check against other objects placed in other strokes.");
    }

    if (ImGui::RadioButton("All Objects", !myBrush.checkOnlyCurrentBatch))
    {
        myBrush.checkOnlyCurrentBatch = false;
    }
    if (ImGui::IsItemHovered())
    {
        ImGui::SetTooltip("Space all painted objects. Check against all painted objects.");
    }

    ImGui::Unindent();
}

void AssetBrush::RenderImGuiSlopeFilter()
{
    if (!ImGui::CollapsingHeader("Slope Filter"))
    {
        return;
    }

    ImGui::Checkbox("Filter by Slope", &myBrush.useSlopeFilter);
    if (ImGui::IsItemHovered())
    {
        ImGui::SetTooltip("Only place on specific terrain angles");
    }

    if (!myBrush.useSlopeFilter)
    {
        return;
    }

    ImGui::Indent();

    ImGui::Text("Min:");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
    ImGui::SliderFloat("##minslope", &myBrush.minSlope, 0.0f, 90.0f, "%.0f");

    ImGui::Text("Max:");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
    ImGui::SliderFloat("##maxslope", &myBrush.maxSlope, 0.0f, 90.0f, "%.0f");

    if (myBrush.minSlope > myBrush.maxSlope)
    {
        ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.0f, 1.0f), "Warning: Min > Max");
    }

    // Visual feedback
    if (myBrush.isValid)
    {
        ImGui::Spacing();

        float normalY = std::abs(myBrush.normal.y);
        float currentSlope = acosf(FMath::Clamp(normalY, 0.0f, 1.0f)) * FMath::RadToDeg;

        ImGui::Text("Cursor: %.0f", currentSlope);
        ImGui::SameLine();

        if (IsSlopeValid(myBrush.normal))
        {
            ImGui::TextColored(ImVec4(0.0f, 1.0f, 0.0f, 1.0f), "OK");
        }
        else
        {
            ImGui::TextColored(ImVec4(1.0f, 0.0f, 0.0f, 1.0f), "Out of range");
        }
    }

    ImGui::Unindent();
}

void AssetBrush::RenderImGuiCursorInfo() const
{
    ImGui::Separator();
    ImGui::Text("Cursor:");

    if (!myBrush.isValid)
    {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(1.0f, 0.0f, 0.0f, 1.0f), "Not over terrain");
        return;
    }

    ImGui::Text("  Pos: (%.0f, %.0f, %.0f)",
        myBrush.position.x, myBrush.position.y, myBrush.position.z);

    float normalY = std::abs(myBrush.normal.y);
    float slope = acosf(FMath::Clamp(normalY, 0.0f, 1.0f)) * FMath::RadToDeg;

    ImGui::Text("  Slope: %.0f", slope);
    ImGui::SameLine();

    if (slope < 10.0f)
    {
        ImGui::TextColored(ImVec4(0.0f, 1.0f, 0.0f, 1.0f), "(Flat)");
    }
    else if (slope < 30.0f)
    {
        ImGui::TextColored(ImVec4(1.0f, 1.0f, 0.0f, 1.0f), "(Gentle)");
    }
    else if (slope < 60.0f)
    {
        ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.0f, 1.0f), "(Steep)");
    }
    else
    {
        ImGui::TextColored(ImVec4(1.0f, 0.0f, 0.0f, 1.0f), "(Cliff)");
    }
}

bool AssetBrush::GetCursorWorldPosition(Tga::Vector3f& anOutPosition) const
{
    if (!myBrush.isValid)
    {
        return false;
    }
  

    anOutPosition = myBrush.position;
    return true;
}

bool AssetBrush::GetCursorWorldNormal(Tga::Vector3f& anOutNormal) const
{
    if (!myBrush.isValid)
    {
        return false;
    }

    anOutNormal = myBrush.normal;
    return true;
}

TerrainMap& AssetBrush::GetTerrainMap()
{
    return myTerrainMap;
}
