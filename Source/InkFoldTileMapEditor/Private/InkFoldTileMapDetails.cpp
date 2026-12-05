// InkFold. All Rights Reserved.

#include "InkFoldTileMapDetails.h"

#include "DetailCategoryBuilder.h"
#include "DetailLayoutBuilder.h"
#include "DetailWidgetRow.h"
#include "InkFoldLayerList.h"
#include "PaperTileLayer.h"
#include "PaperTileMap.h"
#include "UObject/UnrealType.h"

#define LOCTEXT_NAMESPACE "InkFoldTileMapDetails"

TSharedRef<IDetailCustomization> FInkFoldTileMapDetails::MakeInstance(FSimpleDelegate InOnLayersChanged, FSimpleDelegate InOnSelectedLayerChanged, TSharedPtr<FInkFoldEditorState> InState)
{
	return MakeShared<FInkFoldTileMapDetails>(InOnLayersChanged, InOnSelectedLayerChanged, InState);
}

void FInkFoldTileMapDetails::CustomizeDetails(IDetailLayoutBuilder& DetailLayout)
{
	UPaperTileMap* TileMap = nullptr;
	for (const TWeakObjectPtr<UObject>& Object : DetailLayout.GetSelectedObjects())
	{
		if (UPaperTileMap* Candidate = Cast<UPaperTileMap>(Object.Get()))
		{
			TileMap = Candidate;
			break;
		}
	}
	if (!TileMap)
	{
		return;
	}

	// Layers: our own list replaces the raw TileLayers array row.
	IDetailCategoryBuilder& TileMapCategory = DetailLayout.EditCategory(
		"Tile Map", LOCTEXT("TileMapCategory", "Tile Map"), ECategoryPriority::Important);

	DetailLayout.HideProperty(DetailLayout.GetProperty(GET_MEMBER_NAME_CHECKED(UPaperTileMap, TileLayers)));

	TileMapCategory.AddCustomRow(LOCTEXT("LayerListSearchText", "Tile layers layer list"))
	.WholeRowContent()
	[
		SNew(SInkFoldLayerList, TileMap, EditorState)
		.OnLayersChanged(OnLayersChanged)
		.OnSelectedLayerChanged(OnSelectedLayerChanged)
	];

	// Selected layer: its editable properties (includes the InkFold role for typed layers).
	TileMap->ValidateSelectedLayerIndex();
	if (TileMap->TileLayers.IsValidIndex(TileMap->SelectedLayerIndex))
	{
		if (UPaperTileLayer* SelectedLayer = TileMap->TileLayers[TileMap->SelectedLayerIndex])
		{
			IDetailCategoryBuilder& LayerCategory = DetailLayout.EditCategory(
				"SelectedLayer", LOCTEXT("SelectedLayerCategory", "Selected Layer"), ECategoryPriority::Important);

			TArray<UObject*> SelectedLayerObjects;
			SelectedLayerObjects.Add(SelectedLayer);

			for (const FProperty* Property : TFieldRange<FProperty>(SelectedLayer->GetClass()))
			{
				if (Property->HasAnyPropertyFlags(CPF_Edit))
				{
					const EPropertyLocation::Type Location = Property->HasAnyPropertyFlags(CPF_AdvancedDisplay)
						? EPropertyLocation::Advanced : EPropertyLocation::Common;
					LayerCategory.AddExternalObjectProperty(SelectedLayerObjects, Property->GetFName(), Location);
				}
			}
		}
	}

	// Keep the map setup properties near the top, below the layers.
	DetailLayout.EditCategory("Setup", FText::GetEmpty(), ECategoryPriority::Important);
}

#undef LOCTEXT_NAMESPACE
