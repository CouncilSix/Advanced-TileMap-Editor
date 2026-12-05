// InkFold. All Rights Reserved.

#include "InkFoldEditorSettings.h"

#include "InkFoldStyle.h"

UInkFoldEditorSettings::UInkFoldEditorSettings()
	: bDimOtherLayers(InkFoldSettings::DefaultDimEnabled)
	, NonSelectedBrightness(InkFoldSettings::DefaultNonSelectedBrightness)
	, LockedBrightness(InkFoldSettings::DefaultLockedBrightness)
	, DefaultGuideSpacing(InkFoldSettings::DefaultGuideSpacing)
	, LayerListHeight(InkFoldSettings::DefaultLayerListHeight)
{
}

const FInkFoldSavedReference* UInkFoldEditorSettings::FindSavedReference(const FSoftObjectPath& MapPath) const
{
	return SavedReferences.FindByPredicate([&MapPath](const FInkFoldSavedReference& Entry)
		{
			return Entry.MapPath == MapPath;
		});
}

void UInkFoldEditorSettings::StoreSavedReference(const FInkFoldSavedReference& Entry)
{
	RemoveSavedReference(Entry.MapPath);
	SavedReferences.Add(Entry);

	while (SavedReferences.Num() > MaxSavedReferences)
	{
		SavedReferences.RemoveAt(0);
	}
}

void UInkFoldEditorSettings::RemoveSavedReference(const FSoftObjectPath& MapPath)
{
	SavedReferences.RemoveAll([&MapPath](const FInkFoldSavedReference& Entry)
		{
			return Entry.MapPath == MapPath;
		});
}

#if WITH_EDITOR
void UInkFoldEditorSettings::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	if (PropertyChangedEvent.Property && PropertyChangedEvent.Property->GetFName() == GET_MEMBER_NAME_CHECKED(UInkFoldEditorSettings, IconSet))
	{
		FInkFoldStyle::Reload();
		FInkFoldStyle::RunIconCheck(false);
	}
}
#endif
