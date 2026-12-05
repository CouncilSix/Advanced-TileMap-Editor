// InkFold. All Rights Reserved.

#include "InkFoldMapDoctor.h"

#include "InkFoldTileLayer.h"
#include "PaperTileLayer.h"
#include "PaperTileMap.h"
#include "PaperTileSet.h"

#define LOCTEXT_NAMESPACE "InkFoldMapDoctor"

namespace
{
	const InkFoldDoctor::FStandardLayer GStandardLayers[] = {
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

	FInkFoldDoctorIssue MakeIssue(EInkFoldDoctorCode Code, EInkFoldDoctorSeverity Severity, int32 LayerIndex, const FString& LayerName)
	{
		FInkFoldDoctorIssue Issue;
		Issue.Code = Code;
		Issue.Severity = Severity;
		Issue.LayerIndex = LayerIndex;
		Issue.LayerName = LayerName;
		return Issue;
	}

	// Same matching rule as Ensure Default Layers: by name, case-insensitive, first hit.
	int32 FindLayerByName(const UPaperTileMap& Map, const TCHAR* Name)
	{
		for (int32 Index = 0; Index < Map.TileLayers.Num(); ++Index)
		{
			const UPaperTileLayer* Layer = Map.TileLayers[Index].Get();
			if (Layer && Layer->LayerName.ToString().Equals(Name, ESearchCase::IgnoreCase))
			{
				return Index;
			}
		}
		return INDEX_NONE;
	}

	struct FScan
	{
		int32 Occupied = 0;
		int32 Dangling = 0;
		FIntPoint FirstDangling = FIntPoint(-1, -1);
		int32 OutOfRange = 0;
		FIntPoint FirstOutOfRange = FIntPoint(-1, -1);
	};

	FScan ScanLayer(const UPaperTileLayer& Layer)
	{
		FScan Scan;
		for (int32 Y = 0; Y < Layer.GetLayerHeight(); ++Y)
		{
			for (int32 X = 0; X < Layer.GetLayerWidth(); ++X)
			{
				const FPaperTileInfo Cell = Layer.GetCell(X, Y);
				if (Cell.IsValid())
				{
					++Scan.Occupied;
					const UPaperTileSet* Set = Cell.TileSet;
					if (Cell.GetTileIndex() >= Set->GetTileCount())
					{
						if (Scan.OutOfRange++ == 0)
						{
							Scan.FirstOutOfRange = FIntPoint(X, Y);
						}
					}
				}
				else if (Cell.TileSet == nullptr && Cell.PackedTileIndex != INDEX_NONE)
				{
					// A tile index with no tile set: the tile set asset is gone (reference nulled on load) [I].
					if (Scan.Dangling++ == 0)
					{
						Scan.FirstDangling = FIntPoint(X, Y);
					}
				}
			}
		}
		return Scan;
	}
}

TArrayView<const InkFoldDoctor::FStandardLayer> InkFoldDoctor::GetStandardLayers()
{
	return TArrayView<const FStandardLayer>(GStandardLayers);
}

TArray<FInkFoldDoctorIssue> InkFoldDoctor::Run(const UPaperTileMap* Map)
{
	TArray<FInkFoldDoctorIssue> Issues;
	if (!Map)
	{
		return Issues;
	}

	if (Map->TileLayers.Num() == 0)
	{
		Issues.Add(MakeIssue(EInkFoldDoctorCode::NoLayers, EInkFoldDoctorSeverity::Warning, INDEX_NONE, FString()));
		return Issues;
	}

	// Per-layer checks
	for (int32 Index = 0; Index < Map->TileLayers.Num(); ++Index)
	{
		const UPaperTileLayer* Layer = Map->TileLayers[Index].Get();
		if (!Layer)
		{
			Issues.Add(MakeIssue(EInkFoldDoctorCode::NullLayer, EInkFoldDoctorSeverity::Error, Index, FString()));
			continue;
		}

		const FString Name = Layer->LayerName.ToString();

		if (Layer->GetLayerWidth() != Map->MapWidth || Layer->GetLayerHeight() != Map->MapHeight)
		{
			// The stock renderer asserts on this, so it is an error. Content checks would be meaningless: skip them.
			FInkFoldDoctorIssue Issue = MakeIssue(EInkFoldDoctorCode::LayerSizeMismatch, EInkFoldDoctorSeverity::Error, Index, Name);
			Issue.LayerSize = FIntPoint(Layer->GetLayerWidth(), Layer->GetLayerHeight());
			Issue.MapSize = FIntPoint(Map->MapWidth, Map->MapHeight);
			Issues.Add(Issue);
			continue;
		}

		const FScan Scan = ScanLayer(*Layer);

		if (Scan.Dangling > 0)
		{
			FInkFoldDoctorIssue Issue = MakeIssue(EInkFoldDoctorCode::DanglingTileSet, EInkFoldDoctorSeverity::Error, Index, Name);
			Issue.Count = Scan.Dangling;
			Issue.FirstCell = Scan.FirstDangling;
			Issues.Add(Issue);
		}
		if (Scan.OutOfRange > 0)
		{
			FInkFoldDoctorIssue Issue = MakeIssue(EInkFoldDoctorCode::TileOutOfRange, EInkFoldDoctorSeverity::Warning, Index, Name);
			Issue.Count = Scan.OutOfRange;
			Issue.FirstCell = Scan.FirstOutOfRange;
			Issues.Add(Issue);
		}

		const bool bHasData = (Scan.Occupied + Scan.Dangling) > 0;
		if (!bHasData)
		{
			// One note per empty layer; a colliding empty layer gets the more specific note instead.
			Issues.Add(MakeIssue(Layer->GetLayerCollides() ? EInkFoldDoctorCode::CollidesButEmpty : EInkFoldDoctorCode::EmptyLayer,
				EInkFoldDoctorSeverity::Info, Index, Name));
		}
	}

	// Standard role layers
	int32 PrevIndex = INDEX_NONE;
	int32 PrevSpec = INDEX_NONE;
	bool bReportedOrder = false;
	for (int32 Spec = 0; Spec < UE_ARRAY_COUNT(GStandardLayers); ++Spec)
	{
		const FStandardLayer& Standard = GStandardLayers[Spec];
		const int32 Index = FindLayerByName(*Map, Standard.Name);
		if (Index == INDEX_NONE)
		{
			Issues.Add(MakeIssue(EInkFoldDoctorCode::MissingStandardLayer, EInkFoldDoctorSeverity::Warning, INDEX_NONE, Standard.Name));
			continue;
		}

		const UPaperTileLayer* Layer = Map->TileLayers[Index].Get();
		const UInkFoldTileLayer* Typed = Cast<UInkFoldTileLayer>(Layer);
		if (!Typed)
		{
			Issues.Add(MakeIssue(EInkFoldDoctorCode::PlainStandardLayer, EInkFoldDoctorSeverity::Info, Index, Standard.Name));
		}
		else if (Typed->LayerRole != Standard.Role)
		{
			Issues.Add(MakeIssue(EInkFoldDoctorCode::WrongRole, EInkFoldDoctorSeverity::Warning, Index, Standard.Name));
		}

		// Standard layers must keep the standard top-to-bottom order; only the first inversion is reported.
		if (PrevIndex != INDEX_NONE && Index < PrevIndex && !bReportedOrder)
		{
			FInkFoldDoctorIssue Issue = MakeIssue(EInkFoldDoctorCode::LayersOutOfOrder, EInkFoldDoctorSeverity::Warning, Index, Standard.Name);
			Issue.OtherName = GStandardLayers[PrevSpec].Name;
			Issues.Add(Issue);
			bReportedOrder = true;
		}
		PrevIndex = Index;
		PrevSpec = Spec;
	}

	Issues.StableSort([](const FInkFoldDoctorIssue& A, const FInkFoldDoctorIssue& B)
		{
			return static_cast<int32>(A.Severity) > static_cast<int32>(B.Severity);
		});
	return Issues;
}

FText InkFoldDoctor::Describe(const FInkFoldDoctorIssue& Issue)
{
	const FText Name = FText::FromString(Issue.LayerName);
	const FText Count = FText::AsNumber(Issue.Count);
	const FText Cell = FText::FromString(FString::Printf(TEXT("%d,%d"), Issue.FirstCell.X, Issue.FirstCell.Y));

	switch (Issue.Code)
	{
	case EInkFoldDoctorCode::NoLayers:
		return LOCTEXT("NoLayers", "The map has no layers.");
	case EInkFoldDoctorCode::NullLayer:
		return FText::Format(LOCTEXT("NullLayer", "Layer slot {0} is empty (null)."), FText::AsNumber(Issue.LayerIndex));
	case EInkFoldDoctorCode::MissingStandardLayer:
		return FText::Format(LOCTEXT("Missing", "Missing standard layer '{0}' (Ensure Default Layers adds it)."), Name);
	case EInkFoldDoctorCode::PlainStandardLayer:
		return FText::Format(LOCTEXT("Plain", "Layer '{0}' has a standard name but no InkFold role (plain layer)."), Name);
	case EInkFoldDoctorCode::WrongRole:
		return FText::Format(LOCTEXT("WrongRole", "Layer '{0}' has the wrong role for its name."), Name);
	case EInkFoldDoctorCode::LayersOutOfOrder:
		return FText::Format(LOCTEXT("Order", "Layer '{0}' should be below '{1}' (standard layer order)."), Name, FText::FromString(Issue.OtherName));
	case EInkFoldDoctorCode::DanglingTileSet:
		return FText::Format(LOCTEXT("Dangling", "Layer '{0}': {1} tile(s) refer to a missing tile set (first at {2})."), Name, Count, Cell);
	case EInkFoldDoctorCode::TileOutOfRange:
		return FText::Format(LOCTEXT("OutOfRange", "Layer '{0}': {1} tile(s) use an index outside their tile set (first at {2})."), Name, Count, Cell);
	case EInkFoldDoctorCode::LayerSizeMismatch:
		return FText::Format(LOCTEXT("Size", "Layer '{0}' is {1}x{2} but the map is {3}x{4}; rendering can fail."), Name,
			FText::AsNumber(Issue.LayerSize.X), FText::AsNumber(Issue.LayerSize.Y), FText::AsNumber(Issue.MapSize.X), FText::AsNumber(Issue.MapSize.Y));
	case EInkFoldDoctorCode::EmptyLayer:
		return FText::Format(LOCTEXT("Empty", "Layer '{0}' has no tiles."), Name);
	case EInkFoldDoctorCode::CollidesButEmpty:
		return FText::Format(LOCTEXT("CollidesEmpty", "Layer '{0}' has collision enabled but no tiles."), Name);
	}
	return FText::GetEmpty();
}

#undef LOCTEXT_NAMESPACE
