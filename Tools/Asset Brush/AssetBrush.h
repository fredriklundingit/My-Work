#pragma once

#include "BrushTool.h"
#include "TerrainMap.h"
#include "Scene/SceneUtil.h"

#include <unordered_set>

namespace Tga
{
	class ModelShader;
}


inline Tga::StringId(*AssetBrushGetSelectionFunction)();

inline void RegisterAssetBrushGetSelectionFunction(Tga::StringId(*aGetFunction)())
{
	AssetBrushGetSelectionFunction = aGetFunction;
};

enum class PaletteMode : uint8_t
{
	Random,
	Sequential,
};

enum class PlacementMode : uint8_t
{
	HoldAndDrag,
	SingleClick
};

enum class PreviewUpdateMode : uint8_t
{
	Manual,
	OnMove 
};

enum class RotationAxis : uint8_t
{
	X,
	Y,
	Z,
	SurfaceNormal
};

class AssetBrush : public BrushTool
{
public:
	AssetBrush() = default;
	~AssetBrush() override = default;

	static constexpr float MAX_BRUSH_SIZE = 1000.f;

	struct PreviewObject
	{
		std::shared_ptr<Tga::SceneObject> sceneObject;
		bool isValid;

		Tga::Vector2f cachedOffsetTangent;
		Tga::Quaternionf cachedRotation;
		Tga::Vector3f currentTerrainNormal;
		Tga::Vector3f cachedScale;
		Tga::StringId assetPath;
		float pivotOffset = 0.f;
	};


	void Init(const Tga::Vector2i& aViewPortResolution, Tga::Camera* aCamera, Tga::SceneCache* aCache);
	void InitNameCounters();
	void Update(bool isLeftMouseDown);
	void UpdateCursorPosition(const Tga::Vector2f& aViewportMousePos);
	bool HandleInput();
	void UpdatePreviewPositions();

	std::vector<PreviewObject> GeneratePreviewObjects();
	PreviewObject GenerateSinglePreviewObject(Tga::StringId anAssetPath, const std::vector<Tga::Vector3f>& aBatchPositions) const;
	bool ShouldShowPreview() const;
	void MarkDirty() { myNeedsUpdate = true; }
	bool NeedsUpdate() const { return myNeedsUpdate; }

	void RenderBrush() override;
	void RenderImgui();

	TerrainMap& GetTerrainMap();
	bool GetCursorWorldPosition(Tga::Vector3f& anOutPosition) const;
	bool GetCursorWorldNormal(Tga::Vector3f& anOutNormal) const;

private:

	struct OffsetResult
	{
		Tga::Vector3f position;
		Tga::Vector3f normal;
		bool valid;
	};

	struct CellKey
	{
		int x, y, z;
		bool operator==(const CellKey& other) const
		{
			return x == other.x && y == other.y && z == other.z;
		}
	};

	struct CellKeyHash
	{
		size_t operator()(const CellKey& key) const
		{
			size_t h1 = std::hash<int>{}(key.x);
			size_t h2 = std::hash<int>{}(key.y);
			size_t h3 = std::hash<int>{}(key.z);
			return h1 ^ (h2 << 1) ^ (h3 << 2);
		}
	};

	void PlaceObject();
	std::shared_ptr<Tga::SceneObject> PlaceObjectWithAsset(Tga::StringId aAssetPath, std::vector<Tga::Vector3f>& someCurrentBatchPositions) const;
	void PlaceFromPreview();
	void EraseObjects();
	std::shared_ptr<Tga::SceneObject> CreateSceneObjectForAsset(Tga::StringId anAssetPath, const Tga::Vector3f& aPosition, const Tga::Quaternionf& aRotation, const Tga::Vector3f& aScale, float& yOffset) const;
	void ChangeScaleForPreviewObject(float aScaleFactor);
	void ChangeRotationForPreviewObject(float aRotation, RotationAxis aRotationAxis);

	// Calculation helpers
	Tga::Quaternionf CalculateRandomRotation(const Tga::Vector3f& aSurfaceNormal) const;
	Tga::Vector3f CalculateRandomScale() const;
	OffsetResult CalculateOffsetPosition() const;
	void CalculateNewPivot(std::shared_ptr<Tga::SceneObject> anObject, float& aPreviewOffset) const;
	Tga::Vector2i WorldPositionToScreenPixel(const Tga::Vector3f& worldPos) const;
	Tga::Vector3f GetSmoothedNormal(const Tga::Vector2i& aScreenPixel) const;
	static void GetSurfaceTangentFrame(const Tga::Vector3f& normal, Tga::Vector3f& outTangent, Tga::Vector3f& outBitangent);
	static uint64_t GetSpatialKey(int cellX, int cellZ);
	void AddToSpatialGrid(const Tga::Vector3f& position);
	void RebuildSpatialGrid();

	bool IsPositionTooClose(const Tga::Vector3f& aNewPos, float aMinDistance) const;
	static bool IsPositionTooCloseInBatch(const Tga::Vector3f& aNewPos, float aMinDistance, const std::vector<Tga::Vector3f>& someBatchPositions);
	bool IsSlopeValid(const Tga::Vector3f& aNormal) const;

	//IMGui helpers
	void RenderImGuiHeader();
	void RenderImGuiBrushSettings();
	void RenderImGuiRandomization();
	void RenderImGuiObjectSpacing();
	void RenderImGuiSlopeFilter();
	void RenderImGuiAssetPalette();
	void RenderImGuiPositionScatter();
	void RenderImGuiCursorInfo() const;
	void RenderImGuiRotationControls();
	void RenderImGuiScaleControls();

	TerrainMap myTerrainMap;
	Tga::Camera* myCamera = nullptr;
	Tga::SceneCache* myCache = nullptr;
	std::vector<std::pair<uint32_t, Tga::Vector3f>> myPlacedObjects;
	std::unordered_map<CellKey, std::vector<Tga::Vector3f>, CellKeyHash> mySpatialGrid;
	std::unordered_map<std::string, int> myAssetNameCounters;
	float mySpatialCellSize = 10.f;
	std::vector<Tga::StringId> myAssetPalette;
	std::vector<PreviewObject> myCachedPreview;
	Tga::Vector3f myLastPlacedPosition{};
	Tga::Vector3f myLastPreviewRegenPosition;
	Tga::Vector2f myViewportMousePos{};

	PaletteMode myPaletteMode = PaletteMode::Random;
	PlacementMode myPlacementMode = PlacementMode::HoldAndDrag;
	PreviewUpdateMode previewUpdateMode = PreviewUpdateMode::OnMove;

	float myPreviewUpdateThreshold = 50.0f;
	float myNormalSmoothingThreshold = 5.f;
	int mySelectedPaletteIndex = -1;
	int mySequentialIndex = 0;
	int myPlacementCount = 1;
	int myNormalSampleRadius = 2;

	bool myNeedsUpdate = true;
	bool myWasMouseDownLastFrame = false;
	bool myShowPreview = true;
	bool myPreviewNeedsRegeneration = true;
	bool myAdjustPivot = true;
	bool myUseNormalSmoothing = false;
};
