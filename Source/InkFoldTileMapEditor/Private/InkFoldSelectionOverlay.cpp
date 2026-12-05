// InkFold. All Rights Reserved.

#include "InkFoldSelectionOverlay.h"

#include "HAL/PlatformTime.h"
#include "InkFoldEditorState.h"
#include "InkFoldTileSelection.h"
#include "PaperTileMap.h"
#include "SceneManagement.h"

void FInkFoldSelectionOverlay::Rebuild(const FInkFoldTileSelection& Selection)
{
	Edges.Reset();
	bUsingBoundsFallback = false;

	const int32 Width = Selection.GetWidth();
	const int32 Height = Selection.GetHeight();

	for (int32 Y = 0; Y < Height && !bUsingBoundsFallback; ++Y)
	{
		for (int32 X = 0; X < Width; ++X)
		{
			if (!Selection.Contains(X, Y))
			{
				continue;
			}

			// An edge exists wherever a selected cell touches an unselected (or off-grid) neighbour.
			if (!Selection.Contains(X, Y - 1)) { Edges.Add({ X,     Y,     X + 1, Y     }); }
			if (!Selection.Contains(X, Y + 1)) { Edges.Add({ X,     Y + 1, X + 1, Y + 1 }); }
			if (!Selection.Contains(X - 1, Y)) { Edges.Add({ X,     Y,     X,     Y + 1 }); }
			if (!Selection.Contains(X + 1, Y)) { Edges.Add({ X + 1, Y,     X + 1, Y + 1 }); }

			if (Edges.Num() > MaxEdges)
			{
				bUsingBoundsFallback = true;
				break;
			}
		}
	}

	if (bUsingBoundsFallback)
	{
		Edges.Reset();
		FIntRect Bounds;
		if (Selection.GetBounds(Bounds))
		{
			Edges.Add({ Bounds.Min.X, Bounds.Min.Y, Bounds.Max.X, Bounds.Min.Y });
			Edges.Add({ Bounds.Min.X, Bounds.Max.Y, Bounds.Max.X, Bounds.Max.Y });
			Edges.Add({ Bounds.Min.X, Bounds.Min.Y, Bounds.Min.X, Bounds.Max.Y });
			Edges.Add({ Bounds.Max.X, Bounds.Min.Y, Bounds.Max.X, Bounds.Max.Y });
		}
	}
}

void FInkFoldSelectionOverlay::Draw(const FInkFoldEditorState& State, UPaperTileMap* Map, const FTransform& ComponentToWorld, int32 LayerIndex, FPrimitiveDrawInterface* PDI)
{
	const FInkFoldTileSelection& Selection = State.GetSelection();
	if (!Map || !PDI || Selection.IsEmpty() || !Selection.IsCompatibleWith(Map->MapWidth, Map->MapHeight))
	{
		return;
	}

	if (CachedRevision != State.GetSelectionRevision())
	{
		Rebuild(Selection);
		CachedRevision = State.GetSelectionRevision();
	}

	// Alternate two colours along the outline; shifting the phase over time makes the ants march.
	const int32 Phase = FMath::FloorToInt(static_cast<float>(FPlatformTime::Seconds()) * 4.0f);
	const FLinearColor ColorA = FLinearColor::White;
	const FLinearColor ColorB = FLinearColor(0.05f, 0.05f, 0.1f);
	const float DepthBias = 0.0001f;

	for (const FEdge& Edge : Edges)
	{
		const FVector A = ComponentToWorld.TransformPosition(
			Map->GetTilePositionInLocalSpace(static_cast<float>(Edge.X0), static_cast<float>(Edge.Y0), LayerIndex));
		const FVector B = ComponentToWorld.TransformPosition(
			Map->GetTilePositionInLocalSpace(static_cast<float>(Edge.X1), static_cast<float>(Edge.Y1), LayerIndex));

		const bool bFirstColor = (((Edge.X0 + Edge.Y0 + Phase) & 1) == 0);
		PDI->DrawLine(A, B, bFirstColor ? ColorA : ColorB, SDPG_Foreground, 0.0f, DepthBias);
	}
}
