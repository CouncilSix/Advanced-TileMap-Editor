// InkFold. All Rights Reserved.

#include "SInkFoldTilePalette.h"
#include "InkFoldIcons.h"
#include "InkFoldStyle.h"
#include "InkFoldPaletteLogic.h"

#include "AssetRegistry/AssetData.h"
#include "Engine/Texture2D.h"
#include "InkFoldEditorState.h"
#include "PaperTileSet.h"
#include "PropertyCustomizationHelpers.h"   // SObjectPropertyEntryBox
#include "Rendering/DrawElements.h"
#include "Styling/AppStyle.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "InkFoldTilePalette"

//////////////////////////////////////////////////////////////////////////
// SInkFoldTileGrid

void SInkFoldTileGrid::Construct(const FArguments& InArgs)
{
	OnSelection = InArgs._OnSelection;
}

void SInkFoldTileGrid::SetTileSet(UPaperTileSet* InTileSet)
{
	TileSet = InTileSet;
	Texture.Reset();
	SelectionDimensions = FIntPoint::ZeroValue;

	if (InTileSet)
	{
		if (UTexture2D* Sheet = InTileSet->GetTileSheetTexture())
		{
			Texture.Reset(Sheet);

			const FIntPoint Size = Sheet->GetImportedSize();
			Brush = FSlateBrush();
			Brush.SetResourceObject(Sheet);
			Brush.ImageSize = FVector2f(Size.X, Size.Y);
			Brush.DrawAs = ESlateBrushDrawType::Image;
		}
	}

	Invalidate(EInvalidateWidgetReason::Layout | EInvalidateWidgetReason::Paint);
}

void SInkFoldTileGrid::SetSelectionRect(FIntPoint TopLeft, FIntPoint Dimensions)
{
	if (SelectionTopLeft == TopLeft && SelectionDimensions == Dimensions)
	{
		return;
	}

	SelectionTopLeft = TopLeft;
	SelectionDimensions = Dimensions;
	Invalidate(EInvalidateWidgetReason::Paint);
}

FVector2D SInkFoldTileGrid::ComputeDesiredSize(float LayoutScaleMultiplier) const
{
	if (Texture.IsValid())
	{
		const FIntPoint Size = Texture->GetImportedSize();
		return FVector2D(Size.X * Zoom, Size.Y * Zoom);
	}
	return FVector2D(64.0f, 64.0f);
}

int32 SInkFoldTileGrid::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const UPaperTileSet* Set = TileSet.Get();
	if (!Set || !Texture.IsValid())
	{
		return LayerId;
	}

	const FSlateBrush* White = FAppStyle::GetBrush("WhiteBrush");
	const FIntPoint TextureSize = Texture->GetImportedSize();
	const FVector2f FullSize(TextureSize.X * Zoom, TextureSize.Y * Zoom);

	auto DrawBox = [&](const FVector2f& Position, const FVector2f& Size, const FLinearColor& Tint, int32 Layer)
	{
		FSlateDrawElement::MakeBox(OutDrawElements, Layer,
			AllottedGeometry.ToPaintGeometry(Size, FSlateLayoutTransform(Position)),
			White, ESlateDrawEffect::None, Tint);
	};

	// Background, then the tile sheet
	DrawBox(FVector2f::ZeroVector, FullSize, Set->GetBackgroundColor(), LayerId);
	FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 1,
		AllottedGeometry.ToPaintGeometry(FullSize, FSlateLayoutTransform()),
		&Brush, ESlateDrawEffect::None, FLinearColor::White);

	// Tile grid
	const int32 CountX = Set->GetTileCountX();
	const int32 CountY = Set->GetTileCountY();
	const FIntPoint TileSize = Set->GetTileSize();
	const FLinearColor GridColor(1.0f, 1.0f, 1.0f, 0.15f);

	for (int32 X = 0; X <= CountX; ++X)
	{
		const int32 PixelX = (X < CountX) ? Set->GetTileUVFromTileXY(FIntPoint(X, 0)).X
		                                  : Set->GetTileUVFromTileXY(FIntPoint(CountX - 1, 0)).X + TileSize.X;
		DrawBox(FVector2f(PixelX * Zoom, 0.0f), FVector2f(1.0f, FullSize.Y), GridColor, LayerId + 2);
	}
	for (int32 Y = 0; Y <= CountY; ++Y)
	{
		const int32 PixelY = (Y < CountY) ? Set->GetTileUVFromTileXY(FIntPoint(0, Y)).Y
		                                  : Set->GetTileUVFromTileXY(FIntPoint(0, CountY - 1)).Y + TileSize.Y;
		DrawBox(FVector2f(0.0f, PixelY * Zoom), FVector2f(FullSize.X, 1.0f), GridColor, LayerId + 2);
	}

	// H8c: tag marker. A small badge in the top-right corner of every tile that carries a tag (view-only, no undo).
	// Falls back to a small yellow square when the TileTag icon has no source.
	{
		const FSlateBrush* TagMarker = FInkFoldStyle::GetIconBrush(TEXT("TileTag"));
		const float BadgeSize = static_cast<float>(InkFoldIcons::TagBadgeSize);
		for (int32 TagY = 0; TagY < CountY; ++TagY)
		{
			for (int32 TagX = 0; TagX < CountX; ++TagX)
			{
				if (Set->GetTileUserData(TagX + TagY * CountX).IsNone())
				{
					continue;
				}

				const FIntPoint TagUV = Set->GetTileUVFromTileXY(FIntPoint(TagX, TagY));
				FVector2f BadgePosition = FVector2f::ZeroVector;
				if (!InkFoldIcons::TagBadgePosition(TagUV.X * Zoom, TagUV.Y * Zoom, TileSize.X * Zoom, TileSize.Y * Zoom, BadgePosition))
				{
					continue;
				}

				if (TagMarker)
				{
					FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 3,
						AllottedGeometry.ToPaintGeometry(FVector2f(BadgeSize, BadgeSize), FSlateLayoutTransform(BadgePosition)),
						TagMarker, ESlateDrawEffect::None, FLinearColor::White);
				}
				else
				{
					DrawBox(BadgePosition + FVector2f(2.0f, 2.0f), FVector2f(5.0f, 5.0f), FLinearColor(1.0f, 0.85f, 0.2f, 1.0f), LayerId + 3);
				}
			}
		}
	}

	// Selection
	if (SelectionDimensions.X > 0 && SelectionDimensions.Y > 0)
	{
		const FIntPoint TopLeftUV = Set->GetTileUVFromTileXY(SelectionTopLeft);
		const FIntPoint BottomRightUV = Set->GetTileUVFromTileXY(SelectionTopLeft + SelectionDimensions - FIntPoint(1, 1)) + TileSize;
		const FVector2f Position(TopLeftUV.X * Zoom, TopLeftUV.Y * Zoom);
		const FVector2f Size((BottomRightUV.X - TopLeftUV.X) * Zoom, (BottomRightUV.Y - TopLeftUV.Y) * Zoom);

		DrawBox(Position, Size, FLinearColor(0.1f, 0.6f, 1.0f, 0.3f), LayerId + 3);

		const FLinearColor Border = FLinearColor::White;
		DrawBox(Position, FVector2f(Size.X, 2.0f), Border, LayerId + 4);
		DrawBox(FVector2f(Position.X, Position.Y + Size.Y - 2.0f), FVector2f(Size.X, 2.0f), Border, LayerId + 4);
		DrawBox(Position, FVector2f(2.0f, Size.Y), Border, LayerId + 4);
		DrawBox(FVector2f(Position.X + Size.X - 2.0f, Position.Y), FVector2f(2.0f, Size.Y), Border, LayerId + 4);
	}

	return LayerId + 5;
}

bool SInkFoldTileGrid::TileAtPosition(const FGeometry& Geometry, const FPointerEvent& MouseEvent, FIntPoint& OutTile) const
{
	const UPaperTileSet* Set = TileSet.Get();
	if (!Set)
	{
		return false;
	}

	const int32 CountX = Set->GetTileCountX();
	const int32 CountY = Set->GetTileCountY();
	if (CountX <= 0 || CountY <= 0)
	{
		return false;
	}

	const FVector2D Local = Geometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition());
	const FVector2D Pixel = Local / Zoom;

	FIntPoint Tile = Set->GetTileXYFromTextureUV(Pixel, /*bRoundUp=*/ false);
	Tile.X = FMath::Clamp(Tile.X, 0, CountX - 1);
	Tile.Y = FMath::Clamp(Tile.Y, 0, CountY - 1);
	OutTile = Tile;
	return true;
}

void SInkFoldTileGrid::UpdateSelection()
{
	const FIntPoint Min(FMath::Min(DragStart.X, DragEnd.X), FMath::Min(DragStart.Y, DragEnd.Y));
	const FIntPoint Max(FMath::Max(DragStart.X, DragEnd.X), FMath::Max(DragStart.Y, DragEnd.Y));

	SelectionTopLeft = Min;
	SelectionDimensions = Max - Min + FIntPoint(1, 1);

	OnSelection.ExecuteIfBound(SelectionTopLeft, SelectionDimensions);
	Invalidate(EInvalidateWidgetReason::Paint);
}

FReply SInkFoldTileGrid::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		FIntPoint Tile;
		if (TileAtPosition(MyGeometry, MouseEvent, Tile))
		{
			bDragging = true;
			DragStart = Tile;
			DragEnd = Tile;
			UpdateSelection();
			return FReply::Handled().CaptureMouse(SharedThis(this));
		}
	}
	return FReply::Unhandled();
}

FReply SInkFoldTileGrid::OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (bDragging && HasMouseCapture())
	{
		FIntPoint Tile;
		if (TileAtPosition(MyGeometry, MouseEvent, Tile) && Tile != DragEnd)
		{
			DragEnd = Tile;
			UpdateSelection();
		}
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

FReply SInkFoldTileGrid::OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (bDragging && MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		bDragging = false;
		return FReply::Handled().ReleaseMouseCapture();
	}
	return FReply::Unhandled();
}

FReply SInkFoldTileGrid::OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (MouseEvent.IsControlDown())
	{
		Zoom = FMath::Clamp(Zoom + (MouseEvent.GetWheelDelta() > 0.0f ? 0.5f : -0.5f), 0.5f, 8.0f);
		Invalidate(EInvalidateWidgetReason::Layout | EInvalidateWidgetReason::Paint);
		return FReply::Handled();
	}
	return FReply::Unhandled();   // let the scroll box scroll
}

//////////////////////////////////////////////////////////////////////////
// SInkFoldTilePalette

void SInkFoldTilePalette::Construct(const FArguments& InArgs, TSharedRef<FInkFoldEditorState> InState)
{
	State = InState;

	ChildSlot
	[
		SNew(SVerticalBox)

		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(4.0f)
		[
			SNew(SObjectPropertyEntryBox)
			.AllowedClass(UPaperTileSet::StaticClass())
			.ObjectPath(this, &SInkFoldTilePalette::GetTileSetPath)
			.OnObjectChanged(this, &SInkFoldTilePalette::OnTileSetChanged)
			.DisplayThumbnail(false)
		]

		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(4.0f, 0.0f, 4.0f, 4.0f)
		[
			SNew(STextBlock)
			.AutoWrapText(true)
			.Text(LOCTEXT("PaletteHint", "Click or drag to pick tiles. Ctrl + mouse wheel zooms."))
		]

		+ SVerticalBox::Slot()
		.FillHeight(1.0f)
		[
			SNew(SScrollBox)
			.Orientation(Orient_Vertical)
			+ SScrollBox::Slot()
			[
				SNew(SScrollBox)
				.Orientation(Orient_Horizontal)
				+ SScrollBox::Slot()
				[
					SAssignNew(Grid, SInkFoldTileGrid)
					.OnSelection(this, &SInkFoldTilePalette::OnGridSelection)
				]
			]
		]
	];

	State->OnChanged.AddSP(this, &SInkFoldTilePalette::OnStateChanged);
	OnStateChanged();
}

FString SInkFoldTilePalette::GetTileSetPath() const
{
	UPaperTileSet* TileSet = State->GetActiveTileSet();
	return TileSet ? TileSet->GetPathName() : FString();
}

void SInkFoldTilePalette::OnTileSetChanged(const FAssetData& AssetData)
{
	State->SetActiveTileSet(Cast<UPaperTileSet>(AssetData.GetAsset()));
}

void SInkFoldTilePalette::OnGridSelection(FIntPoint TopLeft, FIntPoint Dimensions)
{
	const FInkFoldBrush NewBrush = FInkFoldBrush::FromTileSet(State->GetActiveTileSet(), TopLeft, Dimensions);
	if (!NewBrush.IsValid())
	{
		return;
	}

	// Picking tiles means the user wants to place them (Epic's editor does the same for the eraser).
	if (State->GetActiveTool() == EInkFoldTool::Erase || State->GetActiveTool() == EInkFoldTool::EyeDropper)
	{
		State->SetActiveTool(EInkFoldTool::Paint);
	}
	State->SetBrush(NewBrush);
}

void SInkFoldTilePalette::OnStateChanged()
{
	// Only rebuild the grid when the tile set itself changed; brush/tool changes must not reset the selection.
	UPaperTileSet* Current = State->GetActiveTileSet();
	if (Grid.IsValid())
	{
		Grid->Invalidate(EInvalidateWidgetReason::Paint);   // H8c: a tag edit broadcasts OnChanged; repaint the markers
	}
	if (ShownTileSet.Get() != Current)
	{
		ShownTileSet = Current;
		Grid->SetTileSet(Current);
	}

	// H10: the highlight follows the brush (derived, not stored), so it comes back when the tab is reopened.
	// No match (empty brush, another tile set, a Pick of a flipped-only layout...) leaves the zero size = no highlight.
	if (Grid.IsValid())
	{
		FIntPoint HighlightTopLeft = FIntPoint::ZeroValue;
		FIntPoint HighlightSize = FIntPoint::ZeroValue;
		InkFoldPalette::DeriveSelectionForBrush(State->GetBrush(), Current, HighlightTopLeft, HighlightSize);
		Grid->SetSelectionRect(HighlightTopLeft, HighlightSize);
	}
}

#undef LOCTEXT_NAMESPACE
