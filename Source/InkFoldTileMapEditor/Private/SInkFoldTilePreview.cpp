// InkFold. All Rights Reserved.

#include "SInkFoldTilePreview.h"

#include "Engine/Texture2D.h"
#include "InkFoldEditorState.h"
#include "PaperTileSet.h"
#include "Rendering/DrawElements.h"
#include "Styling/AppStyle.h"
#include "Styling/SlateBrush.h"

void SInkFoldTilePreview::Construct(const FArguments& InArgs, TSharedRef<FInkFoldEditorState> InState, TFunction<FPaperTileInfo()> InGetTile)
{
	StateRef = InState;
	GetTileInfo = MoveTemp(InGetTile);
	BoxSize = FMath::Max(8.0f, InArgs._PreviewSize);

	InState->OnChanged.AddSP(this, &SInkFoldTilePreview::OnStateChanged);
}

void SInkFoldTilePreview::OnStateChanged()
{
	Invalidate(EInvalidateWidgetReason::Paint);
}

FVector2D SInkFoldTilePreview::ComputeDesiredSize(float LayoutScaleMultiplier) const
{
	return FVector2D(BoxSize, BoxSize);
}

int32 SInkFoldTilePreview::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FSlateBrush* White = FAppStyle::GetBrush("WhiteBrush");
	const FVector2f Size = AllottedGeometry.GetLocalSize();
	const FVector2f InnerSize = Size - FVector2f(2.0f, 2.0f);

	// Frame, then the inner background (the tile set's own background colour when there is a tile).
	FSlateDrawElement::MakeBox(OutDrawElements, LayerId,
		AllottedGeometry.ToPaintGeometry(Size, FSlateLayoutTransform()),
		White, ESlateDrawEffect::None, FLinearColor(0.35f, 0.35f, 0.38f, 1.0f));

	const FPaperTileInfo TileInfo = GetTileInfo ? GetTileInfo() : FPaperTileInfo();
	const UPaperTileSet* TileSet = TileInfo.IsValid() ? TileInfo.TileSet.Get() : nullptr;

	const FLinearColor Background = TileSet ? TileSet->GetBackgroundColor() : FLinearColor(0.06f, 0.06f, 0.07f, 1.0f);
	FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 1,
		AllottedGeometry.ToPaintGeometry(InnerSize, FSlateLayoutTransform(FVector2f(1.0f, 1.0f))),
		White, ESlateDrawEffect::None, Background);

	if (TileSet)
	{
		UTexture2D* Sheet = TileSet->GetTileSheetTexture();
		FVector2D TileUV = FVector2D::ZeroVector;
		if (Sheet && TileSet->GetTileUV(TileInfo.GetTileIndex(), TileUV))
		{
			const FIntPoint SheetSize = Sheet->GetImportedSize();
			const FIntPoint TileSize = TileSet->GetTileSize();
			if (SheetSize.X > 0 && SheetSize.Y > 0)
			{
				const float SheetW = static_cast<float>(SheetSize.X);
				const float SheetH = static_cast<float>(SheetSize.Y);

				FSlateBrush TileBrush;
				TileBrush.SetResourceObject(Sheet);
				TileBrush.ImageSize = FVector2f(static_cast<float>(TileSize.X), static_cast<float>(TileSize.Y));
				TileBrush.DrawAs = ESlateBrushDrawType::Image;
				// [U] UVRegion is an FBox2f on 5.7; if the compiler says FBox2D, change the two FVector2f to FVector2D.
				TileBrush.SetUVRegion(FBox2f(
					FVector2f(static_cast<float>(TileUV.X) / SheetW, static_cast<float>(TileUV.Y) / SheetH),
					FVector2f((static_cast<float>(TileUV.X) + TileSize.X) / SheetW, (static_cast<float>(TileUV.Y) + TileSize.Y) / SheetH)));

				FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 2,
					AllottedGeometry.ToPaintGeometry(InnerSize, FSlateLayoutTransform(FVector2f(1.0f, 1.0f))),
					&TileBrush, ESlateDrawEffect::None, FLinearColor::White);
			}
		}
	}

	return LayerId + 3;
}
