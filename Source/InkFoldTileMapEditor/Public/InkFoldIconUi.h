// InkFold. All Rights Reserved.
//
// Phase H8a: small widget helpers that show an icon when the id has a source and a text label otherwise
// (convention 34: a missing icon is never a failure). The icon/text choice is made when the widget is built;
// an icon added later shows up the next time the window (or the row) is built.

#pragma once

#include "CoreMinimal.h"
#include "Widgets/SWidget.h"

namespace InkFoldIconUi
{
	/** SImage of the icon if it has a source, else an STextBlock with FallbackLabel. */
	TSharedRef<SWidget> MakeIconOrText(const TCHAR* Id, const FText& FallbackLabel);

	/** Two-state icon (for example locked / unlocked). Text fallback when neither icon has a source. */
	TSharedRef<SWidget> MakeStateIcon(const TCHAR* OnId, const TCHAR* OffId, const FText& FallbackLabel, TFunction<bool()> IsOn);

	/** Icon whose id is chosen on every paint (for example the shape-fill icon follows the active tool). Text fallback when none of the candidates has a source. */
	TSharedRef<SWidget> MakeDynamicIcon(const TArray<const TCHAR*>& CandidateIds, TFunction<const TCHAR*()> GetId, const FText& FallbackLabel);
}
