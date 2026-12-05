// InkFold. All Rights Reserved.
//
// Phase H8b: an assignable icon set. A data asset with one texture slot per icon id (36). Pick one in
// Editor Preferences > Plugins > InkFold Tile Map Editor > Icons. Slot names EQUAL the icon ids of
// InkFoldIcons.cpp (a test checks both directions), so the editor resolves an id with FindTexture(Id).
//
// Create one: Content Browser > Add > Miscellaneous > Data Asset > InkFoldIconSet.
// Import the PNGs with: Compression = UserInterface2D (RGBA), Filter = Nearest, Mip Gen = NoMipmaps,
// Texture Group = UI. Author sizes: 16x16 (tag marker 8x8); tool/header textures may be 32x32.
// Lives in the Runtime module because it is a saved asset (convention 5).

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "InkFoldIconSet.generated.h"

class UTexture2D;

UCLASS(BlueprintType)
class INKFOLDTILEMAP_API UInkFoldIconSet : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Texture for an icon id (the slot with that exact name), or null if unset / unknown id. */
	UTexture2D* FindTexture(FName Id) const;

	// Tools
	UPROPERTY(EditAnywhere, Category = "Tools") TObjectPtr<UTexture2D> Paint;
	UPROPERTY(EditAnywhere, Category = "Tools") TObjectPtr<UTexture2D> Erase;
	UPROPERTY(EditAnywhere, Category = "Tools") TObjectPtr<UTexture2D> Fill;
	UPROPERTY(EditAnywhere, Category = "Tools") TObjectPtr<UTexture2D> Pick;
	UPROPERTY(EditAnywhere, Category = "Tools") TObjectPtr<UTexture2D> Move;
	UPROPERTY(EditAnywhere, Category = "Tools") TObjectPtr<UTexture2D> MarqueeRect;
	UPROPERTY(EditAnywhere, Category = "Tools") TObjectPtr<UTexture2D> MarqueeEllipse;
	UPROPERTY(EditAnywhere, Category = "Tools") TObjectPtr<UTexture2D> Wand;
	UPROPERTY(EditAnywhere, Category = "Tools") TObjectPtr<UTexture2D> Line;
	UPROPERTY(EditAnywhere, Category = "Tools") TObjectPtr<UTexture2D> Rectangle;
	UPROPERTY(EditAnywhere, Category = "Tools") TObjectPtr<UTexture2D> Oval;

	// Layer state
	UPROPERTY(EditAnywhere, Category = "Layers") TObjectPtr<UTexture2D> LayerVisible;
	UPROPERTY(EditAnywhere, Category = "Layers") TObjectPtr<UTexture2D> LayerHidden;
	UPROPERTY(EditAnywhere, Category = "Layers") TObjectPtr<UTexture2D> LayerLocked;
	UPROPERTY(EditAnywhere, Category = "Layers") TObjectPtr<UTexture2D> LayerUnlocked;

	// Layer actions
	UPROPERTY(EditAnywhere, Category = "Layer Actions") TObjectPtr<UTexture2D> LayerAdd;
	UPROPERTY(EditAnywhere, Category = "Layer Actions") TObjectPtr<UTexture2D> LayerDuplicate;
	UPROPERTY(EditAnywhere, Category = "Layer Actions") TObjectPtr<UTexture2D> LayerDelete;
	UPROPERTY(EditAnywhere, Category = "Layer Actions") TObjectPtr<UTexture2D> LayerUp;
	UPROPERTY(EditAnywhere, Category = "Layer Actions") TObjectPtr<UTexture2D> LayerDown;
	UPROPERTY(EditAnywhere, Category = "Layer Actions") TObjectPtr<UTexture2D> LayerRename;
	UPROPERTY(EditAnywhere, Category = "Layer Actions") TObjectPtr<UTexture2D> DimLayers;

	// Selection combine options
	UPROPERTY(EditAnywhere, Category = "Selection") TObjectPtr<UTexture2D> OpReplace;
	UPROPERTY(EditAnywhere, Category = "Selection") TObjectPtr<UTexture2D> OpAdd;
	UPROPERTY(EditAnywhere, Category = "Selection") TObjectPtr<UTexture2D> OpSubtract;
	UPROPERTY(EditAnywhere, Category = "Selection") TObjectPtr<UTexture2D> OpIntersect;

	// Shape fill
	UPROPERTY(EditAnywhere, Category = "Shapes") TObjectPtr<UTexture2D> RectFilled;
	UPROPERTY(EditAnywhere, Category = "Shapes") TObjectPtr<UTexture2D> RectOutline;
	UPROPERTY(EditAnywhere, Category = "Shapes") TObjectPtr<UTexture2D> OvalFilled;
	UPROPERTY(EditAnywhere, Category = "Shapes") TObjectPtr<UTexture2D> OvalOutline;

	// Transform
	UPROPERTY(EditAnywhere, Category = "Transform") TObjectPtr<UTexture2D> FlipH;
	UPROPERTY(EditAnywhere, Category = "Transform") TObjectPtr<UTexture2D> FlipV;
	UPROPERTY(EditAnywhere, Category = "Transform") TObjectPtr<UTexture2D> RotateCW;
	UPROPERTY(EditAnywhere, Category = "Transform") TObjectPtr<UTexture2D> RotateCCW;

	// Marker
	UPROPERTY(EditAnywhere, Category = "Marker") TObjectPtr<UTexture2D> TileTag;
};
