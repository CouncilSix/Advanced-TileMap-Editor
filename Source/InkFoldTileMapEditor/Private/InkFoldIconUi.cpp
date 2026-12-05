// InkFold. All Rights Reserved.

#include "InkFoldIconUi.h"

#include "InkFoldStyle.h"
#include "Styling/SlateBrush.h"
#include "Styling/StyleDefaults.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Text/STextBlock.h"

TSharedRef<SWidget> InkFoldIconUi::MakeIconOrText(const TCHAR* Id, const FText& FallbackLabel)
{
	if (const FSlateBrush* Brush = FInkFoldStyle::GetIconBrush(Id))
	{
		return SNew(SImage).Image(Brush);
	}
	return SNew(STextBlock).Text(FallbackLabel);
}

TSharedRef<SWidget> InkFoldIconUi::MakeStateIcon(const TCHAR* OnId, const TCHAR* OffId, const FText& FallbackLabel, TFunction<bool()> IsOn)
{
	if (!FInkFoldStyle::GetIconBrush(OnId) && !FInkFoldStyle::GetIconBrush(OffId))
	{
		return SNew(STextBlock).Text(FallbackLabel);
	}

	return SNew(SImage)
		.Image_Lambda([OnId, OffId, IsOn]() -> const FSlateBrush*
			{
				const FSlateBrush* Brush = FInkFoldStyle::GetIconBrush(IsOn() ? OnId : OffId);
				return Brush ? Brush : FStyleDefaults::GetNoBrush();
			});
}

TSharedRef<SWidget> InkFoldIconUi::MakeDynamicIcon(const TArray<const TCHAR*>& CandidateIds, TFunction<const TCHAR*()> GetId, const FText& FallbackLabel)
{
	bool bAny = false;
	for (const TCHAR* Candidate : CandidateIds)
	{
		bAny |= (FInkFoldStyle::GetIconBrush(Candidate) != nullptr);
	}
	if (!bAny)
	{
		return SNew(STextBlock).Text(FallbackLabel);
	}

	return SNew(SImage)
		.Image_Lambda([GetId]() -> const FSlateBrush*
			{
				const FSlateBrush* Brush = FInkFoldStyle::GetIconBrush(GetId());
				return Brush ? Brush : FStyleDefaults::GetNoBrush();
			});
}
