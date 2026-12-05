// InkFold. All Rights Reserved.
//
// Typed tile map layer: a UPaperTileLayer plus a LayerRole.
//
// IMPORTANT: only layers created through InkFold code (the InkFold editor's layer list, Ensure Default
// Layers, or any explicit NewObject<UInkFoldTileLayer>()) are this subclass. Layers added with the
// stock Tile Map editor's "+" button are plain UPaperTileLayer with no role. Code reading LayerRole
// must treat a failed Cast<UInkFoldTileLayer> as "unclassified", not as an error.

#pragma once

#include "CoreMinimal.h"
#include "PaperTileLayer.h"
#include "InkFoldTileLayerRole.h"
#include "InkFoldTileLayer.generated.h"

UCLASS()
class INKFOLDTILEMAP_API UInkFoldTileLayer : public UPaperTileLayer
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "InkFold Tile Layer")
	EInkFoldTileLayerRole LayerRole = EInkFoldTileLayerRole::None;
};