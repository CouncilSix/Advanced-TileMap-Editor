// InkFold. All Rights Reserved.

#include "InkFoldPreviewTileMapComponent.h"

#include "InkFoldEditorState.h"
#include "PaperTileLayer.h"
#include "PaperTileMap.h"

InkFoldLayerLook::FDimPlan InkFoldPreview::MakeDimPlan(const UPaperTileMap* Map, const FInkFoldEditorState& State)
{
	TArray<bool> LockedPerLayer;
	int32 SelectedIndex = INDEX_NONE;

	if (Map)
	{
		LockedPerLayer.Reserve(Map->TileLayers.Num());
		for (const TObjectPtr<UPaperTileLayer>& Layer : Map->TileLayers)
		{
			LockedPerLayer.Add(State.IsLayerLocked(Layer.Get()));   // null is never locked
		}
		SelectedIndex = Map->SelectedLayerIndex;
	}

	return InkFoldLayerLook::BuildDimPlan(SelectedIndex, LockedPerLayer, State.GetDimSettings());
}

namespace
{
	/** Restores the real layer colours when it goes out of scope, whatever path the function leaves by. */
	struct FLayerColorGuard
	{
		struct FSaved
		{
			UPaperTileLayer* Layer = nullptr;
			FLinearColor Color = FLinearColor::White;
		};

		TArray<FSaved> Saved;

		~FLayerColorGuard()
		{
			for (const FSaved& Entry : Saved)
			{
				Entry.Layer->SetLayerColor(Entry.Color);
			}
		}
	};
}

FPrimitiveSceneProxy* UInkFoldPreviewTileMapComponent::CreateSceneProxy()
{
	UPaperTileMap* Map = TileMap.Get();
	const TSharedPtr<FInkFoldEditorState> State = DimState.Pin();
	if (!Map || !State.IsValid())
	{
		return Super::CreateSceneProxy();
	}

	const InkFoldLayerLook::FDimPlan Plan = InkFoldPreview::MakeDimPlan(Map, *State);
	if (Plan.IsIdentity() || Plan.Multipliers.Num() != Map->TileLayers.Num())
	{
		return Super::CreateSceneProxy();   // nothing to dim: the stock behaviour, untouched
	}

	FLayerColorGuard Guard;
	for (int32 Index = 0; Index < Map->TileLayers.Num(); ++Index)
	{
		UPaperTileLayer* Layer = Map->TileLayers[Index].Get();
		if (!Layer)
		{
			continue;
		}

		FLayerColorGuard::FSaved& Entry = Guard.Saved.AddDefaulted_GetRef();
		Entry.Layer = Layer;
		Entry.Color = Layer->GetLayerColor();
		Layer->SetLayerColor(InkFoldLayerLook::ApplyBrightness(Entry.Color, Plan.Multipliers[Index]));
	}

	return Super::CreateSceneProxy();   // the guard restores every colour right after this returns
}
