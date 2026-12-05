// InkFold. All Rights Reserved.

#include "InkFoldTileMapEditorUtils.h"

#include "UObject/UObjectIterator.h"
#include "Engine/Engine.h"              // UEngine::CopyPropertiesForUnrelatedObjects
#include "InkFoldTileLayer.h"
#include "InkFoldTileLayerRole.h"
#include "PaperTileLayer.h"
#include "PaperTileMap.h"
#include "PaperTileMapComponent.h"
#include "ScopedTransaction.h"
#include "UObject/UnrealType.h"

#define LOCTEXT_NAMESPACE "InkFoldEditor"

namespace
{
	struct FDefaultLayerSpec
	{
		FString Name;
		EInkFoldTileLayerRole Role;
	};

	// Top -> bottom, matching TileLayers array order and Epic's layer list (index 0 = top/front).
	// Markers' position is irrelevant at runtime (ProcessTileSpawns hides it after scanning).
	const TArray<FDefaultLayerSpec>& GetDefaultLayerSpecs()
	{
		static const TArray<FDefaultLayerSpec> Specs = {
			{ TEXT("Markers"),      EInkFoldTileLayerRole::Markers },
			{ TEXT("Overhead"),     EInkFoldTileLayerRole::Overhead },
			{ TEXT("Wall_Decor"),   EInkFoldTileLayerRole::WallDecor },
			{ TEXT("Walls"),        EInkFoldTileLayerRole::Walls },
			{ TEXT("Shadows"),      EInkFoldTileLayerRole::Shadows },
			{ TEXT("Foliage"),      EInkFoldTileLayerRole::Foliage },
			{ TEXT("Ground_Decor"), EInkFoldTileLayerRole::GroundDecor },
			{ TEXT("Ground"),       EInkFoldTileLayerRole::Ground },
			{ TEXT("BelowGround"),  EInkFoldTileLayerRole::BelowGround },
			{ TEXT("Background"),   EInkFoldTileLayerRole::Background },
		};
		return Specs;
	}

	// Per-role collision for NEWLY CREATED layers only (replaced layers keep their own settings).
	void ApplyDefaultCollisionForRole(UInkFoldTileLayer* NewLayer, EInkFoldTileLayerRole Role)
	{
		NewLayer->SetLayerCollides(false);

		switch (Role)
		{
		case EInkFoldTileLayerRole::Ground:
			NewLayer->SetLayerCollides(true);
			NewLayer->SetLayerCollisionThickness(/*bShouldOverride=*/true, /*OverrideValue=*/10.f);
			break;

		case EInkFoldTileLayerRole::Walls:
			NewLayer->SetLayerCollides(true);
			NewLayer->SetLayerCollisionThickness(/*bShouldOverride=*/true, /*OverrideValue=*/300.f);
			break;

		default:
			break;
		}
	}

	UPaperTileLayer* FindLayerByName(const UPaperTileMap* Map, const FString& Name)
	{
		for (UPaperTileLayer* Layer : Map->TileLayers)
		{
			if (Layer && Layer->LayerName.ToString().Equals(Name, ESearchCase::IgnoreCase))
			{
				return Layer;
			}
		}
		return nullptr;
	}

	enum class EPlanAction : uint8
	{
		None,       // present, typed, role already right
		FixRole,    // present, typed, wrong role
		Replace,    // present as a plain UPaperTileLayer: swap in place for a typed one
		Insert      // missing
	};

	struct FPlanEntry
	{
		const FDefaultLayerSpec* Spec = nullptr;
		UPaperTileLayer* Existing = nullptr;
		EPlanAction Action = EPlanAction::None;
	};
}

bool FInkFoldTileMapEditorUtils::EnsureDefaultLayersOnAsset(UPaperTileMap* TileMapAsset)
{
	if (!TileMapAsset)
	{
		return false;
	}

	// Plan first, before any transaction, so "nothing to do" never creates an empty undo step.
	TArray<FPlanEntry> Plan;
	bool bAnyWork = false;
	for (const FDefaultLayerSpec& Spec : GetDefaultLayerSpecs())
	{
		FPlanEntry Entry;
		Entry.Spec = &Spec;
		Entry.Existing = FindLayerByName(TileMapAsset, Spec.Name);

		if (!Entry.Existing)
		{
			Entry.Action = EPlanAction::Insert;
		}
		else if (const UInkFoldTileLayer* Typed = Cast<UInkFoldTileLayer>(Entry.Existing))
		{
			Entry.Action = (Typed->LayerRole != Spec.Role) ? EPlanAction::FixRole : EPlanAction::None;
		}
		else
		{
			Entry.Action = EPlanAction::Replace;
		}

		bAnyWork |= (Entry.Action != EPlanAction::None);
		Plan.Add(Entry);
	}

	if (!bAnyWork)
	{
		return false;
	}

	const FScopedTransaction Transaction(LOCTEXT("EnsureDefaultLayersTransaction", "Ensure Default Layers"));
	TileMapAsset->SetFlags(RF_Transactional);
	TileMapAsset->Modify();   // covers TileLayers and SelectedLayerIndex

	// Remember the selected layer so the selection follows it across inserts/replacements.
	UPaperTileLayer* SelectedBefore = TileMapAsset->TileLayers.IsValidIndex(TileMapAsset->SelectedLayerIndex)
		? TileMapAsset->TileLayers[TileMapAsset->SelectedLayerIndex].Get() : nullptr;

	// Cursor walks forward through the array: a missing layer lands right after the previous
	// spec's layer. Existing layers are never reordered.
	int32 Cursor = 0;
	int32 NumInserted = 0;
	int32 NumReplaced = 0;
	int32 NumRoleFixed = 0;

	for (const FPlanEntry& Entry : Plan)
	{
		const FDefaultLayerSpec& Spec = *Entry.Spec;

		switch (Entry.Action)
		{
		case EPlanAction::None:
		{
			const int32 Index = TileMapAsset->TileLayers.Find(Entry.Existing);
			Cursor = FMath::Max(Cursor, Index + 1);
			break;
		}

		case EPlanAction::FixRole:
		{
			UInkFoldTileLayer* Typed = CastChecked<UInkFoldTileLayer>(Entry.Existing);
			Typed->SetFlags(RF_Transactional);
			Typed->Modify();
			Typed->LayerRole = Spec.Role;

			const int32 Index = TileMapAsset->TileLayers.Find(Entry.Existing);
			Cursor = FMath::Max(Cursor, Index + 1);
			++NumRoleFixed;
			break;
		}

		case EPlanAction::Replace:
		{
			const int32 Index = TileMapAsset->TileLayers.Find(Entry.Existing);
			check(Index != INDEX_NONE);

			UInkFoldTileLayer* NewLayer = NewObject<UInkFoldTileLayer>(TileMapAsset, NAME_None, RF_Transactional);

			// [U] Copies same-named properties across the two classes, including the private tile
			// data, so painted tiles and per-layer settings survive. Verify with test V1(c).
			UEngine::FCopyPropertiesForUnrelatedObjectsParams CopyParams;
			CopyParams.bDoDelta = false;
			UEngine::CopyPropertiesForUnrelatedObjects(Entry.Existing, NewLayer, CopyParams);

			NewLayer->LayerName = FText::FromString(Spec.Name);
			NewLayer->LayerRole = Spec.Role;

			TileMapAsset->TileLayers[Index] = NewLayer;
			if (SelectedBefore == Entry.Existing)
			{
				SelectedBefore = NewLayer;
			}

			Cursor = FMath::Max(Cursor, Index + 1);
			++NumReplaced;
			break;
		}

		case EPlanAction::Insert:
		{
			UInkFoldTileLayer* NewLayer = NewObject<UInkFoldTileLayer>(TileMapAsset, NAME_None, RF_Transactional);
			NewLayer->LayerName = FText::FromString(Spec.Name);
			NewLayer->LayerRole = Spec.Role;
			NewLayer->DestructiveAllocateMap(TileMapAsset->MapWidth, TileMapAsset->MapHeight);
			ApplyDefaultCollisionForRole(NewLayer, Spec.Role);

			TileMapAsset->TileLayers.Insert(NewLayer, Cursor);
			++Cursor;
			++NumInserted;
			break;
		}
		}
	}

	// Keep the same layer selected (indices shifted).
	if (SelectedBefore)
	{
		const int32 NewIndex = TileMapAsset->TileLayers.Find(SelectedBefore);
		if (NewIndex != INDEX_NONE)
		{
			TileMapAsset->SelectedLayerIndex = NewIndex;
		}
	}
	TileMapAsset->ValidateSelectedLayerIndex();

	// Refresh: asset-level change, then an explicit TileLayers notification (what our window's
	// Details refresh listens for), then rebuild every tile map component (same pattern
	// UPaperTileSet::PostEditChangeProperty uses).
	TileMapAsset->PostEditChange();

	if (FProperty* LayersProperty = FindFProperty<FProperty>(UPaperTileMap::StaticClass(), GET_MEMBER_NAME_CHECKED(UPaperTileMap, TileLayers)))
	{
		FPropertyChangedEvent ChangedEvent(LayersProperty, EPropertyChangeType::ArrayAdd);
		FCoreUObjectDelegates::OnObjectPropertyChanged.Broadcast(TileMapAsset, ChangedEvent);
	}

	// Refresh every live component that renders this map (placed in a level, or in a preview scene).
	for (TObjectIterator<UPaperTileMapComponent> It; It; ++It)
	{
		UPaperTileMapComponent* Component = *It;
		if (IsValid(Component) && Component->TileMap == TileMapAsset)
		{
			Component->MarkRenderStateDirty();
		}
	}

	UE_LOG(LogTemp, Log, TEXT("[InkFoldTileMapEditor] Ensure Default Layers on '%s': %d inserted, %d converted to InkFold type, %d role(s) fixed."),
		*TileMapAsset->GetName(), NumInserted, NumReplaced, NumRoleFixed);

	return true;
}

#undef LOCTEXT_NAMESPACE
