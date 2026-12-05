// InkFold. All Rights Reserved.

#include "InkFoldTileTags.h"

#include "PaperTileSet.h"

FName InkFoldTileTags::NormalizeTag(const FString& Text)
{
	FString Trimmed = Text;
	Trimmed.TrimStartAndEndInline();
	if (Trimmed.Len() > MaxTagLength)
	{
		Trimmed.LeftInline(MaxTagLength);
		Trimmed.TrimEndInline();
	}
	return Trimmed.IsEmpty() ? FName() : FName(*Trimmed);
}

InkFoldTileTags::FSetTagPlan InkFoldTileTags::PlanSetTag(const TArray<int32>& TileIndices, int32 TileCount, FName NewTag, TFunctionRef<FName(int32)> GetCurrentTag)
{
	FSetTagPlan Plan;

	TSet<int32> Seen;
	int32 NumUsable = 0;
	for (const int32 Index : TileIndices)
	{
		if (Index < 0 || Index >= TileCount || Seen.Contains(Index))
		{
			continue;
		}
		Seen.Add(Index);
		++NumUsable;

		if (GetCurrentTag(Index) != NewTag)
		{
			Plan.TileIndices.Add(Index);
		}
	}

	if (NumUsable == 0)
	{
		Plan.Outcome = ESetTagOutcome::NoTiles;
	}
	else
	{
		Plan.Outcome = Plan.TileIndices.Num() > 0 ? ESetTagOutcome::Apply : ESetTagOutcome::NoChange;
	}
	return Plan;
}

InkFoldTileTags::FSelectByTagPlan InkFoldTileTags::PlanSelectByTag(int32 Width, int32 Height, TFunctionRef<FPaperTileInfo(int32, int32)> GetCell, TFunctionRef<FName(const FPaperTileInfo&)> GetTag, FName Tag)
{
	FSelectByTagPlan Plan;
	if (Tag.IsNone())
	{
		Plan.Outcome = ESelectByTagOutcome::NoTag;
		return Plan;
	}

	for (int32 Y = 0; Y < Height; ++Y)
	{
		for (int32 X = 0; X < Width; ++X)
		{
			const FPaperTileInfo Cell = GetCell(X, Y);
			if (Cell.IsValid() && GetTag(Cell) == Tag)
			{
				Plan.Cells.Add(FIntPoint(X, Y));
			}
		}
	}

	Plan.Outcome = Plan.Cells.Num() > 0 ? ESelectByTagOutcome::Apply : ESelectByTagOutcome::NoMatch;
	return Plan;
}

FName InkFoldTileTags::GetTileTag(const FPaperTileInfo& Info)
{
	if (!Info.IsValid())
	{
		return FName();
	}
	return Info.TileSet->GetTileUserData(Info.GetTileIndex());
}

InkFoldTileTags::FSetTagPlan InkFoldTileTags::PlanSetTagForSet(const UPaperTileSet* TileSet, const TArray<int32>& TileIndices, FName NewTag)
{
	if (!TileSet)
	{
		return FSetTagPlan();
	}

	// Drop indices that have no metadata slot, so ApplyTag always writes exactly what the plan says
	// (and a transaction opened for a plan is never empty).
	TArray<int32> Usable;
	for (const int32 Index : TileIndices)
	{
		if (TileSet->GetTileMetadata(Index) != nullptr)
		{
			Usable.Add(Index);
		}
	}

	return PlanSetTag(Usable, TileSet->GetTileCount(), NewTag,
		[TileSet](int32 Index) { return TileSet->GetTileUserData(Index); });
}

int32 InkFoldTileTags::ApplyTag(UPaperTileSet* TileSet, const FSetTagPlan& Plan, FName Tag)
{
	if (!TileSet || Plan.Outcome != ESetTagOutcome::Apply)
	{
		return 0;
	}

	TileSet->SetFlags(RF_Transactional);
	TileSet->Modify();   // undo snapshot + dirties the tile set package; the caller's transaction is already open

	int32 NumWritten = 0;
	for (const int32 Index : Plan.TileIndices)
	{
		if (FPaperTileMetadata* Metadata = TileSet->GetMutableTileMetadata(Index))
		{
			Metadata->UserDataName = Tag;
			++NumWritten;
		}
	}
	return NumWritten;
}
