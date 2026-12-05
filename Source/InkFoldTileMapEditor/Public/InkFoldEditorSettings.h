// InkFold. All Rights Reserved.
//
// Phase H5: per-user editor defaults, shown in Editor Preferences. EDITOR module only: never saved into any
// asset and never part of the Runtime module. Only raw values are stored here; they are validated by the pure
// InkFoldSettings::Sanitize* functions when read (so a hand-edited .ini cannot break the editor).
// Read once when a window opens (FInkFoldEditorState constructor); changing a value affects windows opened
// afterwards. The layer list height is written back by the layer list grip when a drag ends.
//
// H8b: also the assignable icon set. Changing it calls FInkFoldStyle::Reload() (windows opened afterwards
// are guaranteed to use it; windows already open may keep the old look [U]).
//
// H10 (replaces the H8 file whole): SavedReferences. The reference image of a window is remembered PER TILE MAP
// (by the map's asset path) in the user's config, never in the tile map asset (convention 26). The array has no
// Edit specifier, so it does not appear on the Editor Preferences page [I]. It is written when the window closes
// and read when a window opens; entries are validated by InkFoldSettings::SanitizeReference.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "InkFoldSettingsLogic.h"
#include "UObject/SoftObjectPath.h"
#include "UObject/SoftObjectPtr.h"
#include "InkFoldEditorSettings.generated.h"

class UInkFoldIconSet;
class UTexture2D;

/** One remembered reference image: which map it belongs to, which texture, and its placement. */
USTRUCT()
struct FInkFoldSavedReference
{
	GENERATED_BODY()

	UPROPERTY()
	FSoftObjectPath MapPath;

	UPROPERTY()
	TSoftObjectPtr<UTexture2D> Texture;

	UPROPERTY()
	bool bVisible = true;

	UPROPERTY()
	float Opacity = 0.5f;

	UPROPERTY()
	float Scale = 1.0f;

	UPROPERTY()
	float OffsetX = 0.0f;

	UPROPERTY()
	float OffsetY = 0.0f;
};

UCLASS(config = EditorPerProjectUserSettings, meta = (DisplayName = "InkFold Tile Map Editor"))
class INKFOLDTILEMAPEDITOR_API UInkFoldEditorSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UInkFoldEditorSettings();

	/** Dim the layers other than the selected one (and locked layers) when a window opens. */
	UPROPERTY(config, EditAnywhere, Category = "Layers")
	bool bDimOtherLayers;

	/** Brightness of layers other than the selected one. 1 = no dim, 0.5 = 50% dim. */
	UPROPERTY(config, EditAnywhere, Category = "Layers", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float NonSelectedBrightness;

	/** Brightness of locked layers (the stronger dim wins, they do not stack). 0.25 = 75% dim. */
	UPROPERTY(config, EditAnywhere, Category = "Layers", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float LockedBrightness;

	/** Distance between chunk guide lines, in tiles, when a window opens. */
	UPROPERTY(config, EditAnywhere, Category = "View", meta = (ClampMin = "1", ClampMax = "1024"))
	int32 DefaultGuideSpacing;

	/** Height of the layer list in the Details panel. Updated when you drag the grip under the list. */
	UPROPERTY(config, EditAnywhere, Category = "Layers", meta = (ClampMin = "60.0", ClampMax = "1200.0"))
	float LayerListHeight;

	/** Optional icon set (a UInkFoldIconSet data asset). An icon in the set wins over the PNG/SVG files in the plugin's Resources/Icons folder. Empty = use the files. */
	UPROPERTY(config, EditAnywhere, Category = "Icons")
	TSoftObjectPtr<UInkFoldIconSet> IconSet;

	/** H10: remembered reference images, one per tile map. Not shown in Editor Preferences. Oldest entries are dropped past MaxSavedReferences. */
	UPROPERTY(config)
	TArray<FInkFoldSavedReference> SavedReferences;

	static constexpr int32 MaxSavedReferences = 64;

	/** Null if nothing is remembered for this map. The pointer is valid until the array changes. */
	const FInkFoldSavedReference* FindSavedReference(const FSoftObjectPath& MapPath) const;

	/** Replaces any entry of the same map and appends this one (newest last); drops the oldest past the cap. Does not write the .ini: the caller calls SaveConfig(). */
	void StoreSavedReference(const FInkFoldSavedReference& Entry);

	/** Forgets the entry of this map, if any. Does not write the .ini. */
	void RemoveSavedReference(const FSoftObjectPath& MapPath);

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
};
