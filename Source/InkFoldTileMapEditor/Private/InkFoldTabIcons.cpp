// InkFold. All Rights Reserved.

#include "InkFoldTabIcons.h"

namespace
{
	// Fallbacks are the engine brushes the tabs used before H9 (Toolbox, Viewport, Details);
	// the new tabs borrow the Toolbox brush so no tab is ever blank. H9e adds Palette (the tile palette tab).
	const InkFoldTabIcons::FTabIconSpec GTabIconSpecs[] = {
		{ TEXT("Viewport"), TEXT("LevelEditor.Tabs.Viewports") },
		{ TEXT("Toolbox"),  TEXT("LevelEditor.Tabs.Modes") },
		{ TEXT("Details"),  TEXT("LevelEditor.Tabs.Details") },
		{ TEXT("Replace"),  TEXT("LevelEditor.Tabs.Modes") },
		{ TEXT("ViewAids"), TEXT("LevelEditor.Tabs.Modes") },
		{ TEXT("Doctor"),   TEXT("LevelEditor.Tabs.Modes") },
		{ TEXT("Palette"),  TEXT("LevelEditor.Tabs.Modes") },
	};
}

TArrayView<const InkFoldTabIcons::FTabIconSpec> InkFoldTabIcons::GetTabIconSpecs()
{
	return TArrayView<const FTabIconSpec>(GTabIconSpecs);
}

const InkFoldTabIcons::FTabIconSpec* InkFoldTabIcons::FindTabSpec(const TCHAR* Id)
{
	if (!Id)
	{
		return nullptr;
	}
	for (const FTabIconSpec& Spec : GTabIconSpecs)
	{
		if (FCString::Strcmp(Spec.Id, Id) == 0)
		{
			return &Spec;
		}
	}
	return nullptr;
}

FString InkFoldTabIcons::BrushNameFor(const FTabIconSpec& Spec)
{
	return FString(BrushPrefix) + Spec.Id;
}

FString InkFoldTabIcons::FileStemFor(const FTabIconSpec& Spec)
{
	return FString(TEXT("Icons/Tabs/InkFoldTab_")) + Spec.Id;
}
