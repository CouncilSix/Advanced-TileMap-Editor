// InkFold. All Rights Reserved.

#include "InkFoldCollisionOverlay.h"

#include "PaperTileSet.h"

TArray<InkFoldCollision::FRun> InkFoldCollision::PlanRuns(int32 Width, int32 Height, bool bLayerCollides, TFunctionRef<bool(int32, int32)> CellHasCollision)
{
	TArray<FRun> Runs;
	if (!bLayerCollides || Width <= 0 || Height <= 0)
	{
		return Runs;
	}

	for (int32 Y = 0; Y < Height; ++Y)
	{
		int32 RunStart = INDEX_NONE;

		// One step past the last column closes a run that reaches the right edge.
		for (int32 X = 0; X <= Width; ++X)
		{
			const bool bHit = (X < Width) && CellHasCollision(X, Y);
			if (bHit)
			{
				if (RunStart == INDEX_NONE)
				{
					RunStart = X;
				}
			}
			else if (RunStart != INDEX_NONE)
			{
				FRun& Run = Runs.AddDefaulted_GetRef();
				Run.Y = Y;
				Run.X0 = RunStart;
				Run.X1 = X;
				RunStart = INDEX_NONE;
			}
		}
	}
	return Runs;
}

bool InkFoldCollision::TileHasCollision(const FPaperTileInfo& Cell)
{
	if (!Cell.IsValid())
	{
		return false;
	}

	const UPaperTileSet* TileSet = Cell.TileSet;
	if (!TileSet)
	{
		return false;
	}

	const FPaperTileMetadata* Metadata = TileSet->GetTileMetadata(Cell.GetTileIndex());
	return Metadata && Metadata->HasCollision();
}

TArray<InkFoldCollision::FRun> InkFoldCollision::PlanForLayer(const UPaperTileLayer* Layer)
{
	if (!Layer)
	{
		return TArray<FRun>();
	}

	return PlanRuns(Layer->GetLayerWidth(), Layer->GetLayerHeight(), Layer->GetLayerCollides(),
		[Layer](int32 CellX, int32 CellY) { return TileHasCollision(Layer->GetCell(CellX, CellY)); });
}
