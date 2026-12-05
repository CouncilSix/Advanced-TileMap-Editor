// InkFold. All Rights Reserved.

#include "InkFoldStyle.h"

#include "Brushes/SlateImageBrush.h"
#include "Engine/Texture2D.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "InkFoldEditorSettings.h"
#include "InkFoldIconSet.h"
#include "InkFoldIcons.h"
#include "InkFoldTabIcons.h"
#include "Styling/AppStyle.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/Paths.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateStyle.h"
#include "Styling/SlateStyleRegistry.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
	struct FIconEntry
	{
		const InkFoldIcons::FIconSpec* Spec = nullptr;
		FSlateBrush* Small = nullptr;   // owned by the style set
		FSlateBrush* Large = nullptr;   // null unless the spec has a large variant
		InkFoldIcons::EIconSource Source = InkFoldIcons::EIconSource::None;
		FString PngPath1x;              // PNG actually used for the small brush (empty if none)
		FString PngPath2x;              // PNG actually used for the large brush (empty if none)
		TWeakObjectPtr<UTexture2D> IconSetTexture;
	};

	TSharedPtr<FSlateStyleSet> GStyleSet;
	TArray<FIconEntry> GEntries;
	TMap<FName, int32> GIndexById;
	FString GIconDir;
	TStrongObjectPtr<UInkFoldIconSet> GIconSetHold;   // keeps the icon set and its textures alive
	TUniquePtr<FAutoConsoleCommand> GIconCheckCommand;

	// H9b: tab icon brushes (persistent, mutated in place: convention 37)
	struct FTabEntry
	{
		const InkFoldTabIcons::FTabIconSpec* Spec = nullptr;
		FSlateBrush* Brush = nullptr;   // owned by the style set
		bool bHasSource = false;
	};
	TArray<FTabEntry> GTabEntries;

	FSlateBrush* MakeBlankBrush(int32 Size)
	{
		FSlateBrush* Brush = new FSlateBrush();
		Brush->DrawAs = ESlateBrushDrawType::NoDrawType;
		Brush->ImageSize = FVector2f(static_cast<float>(Size), static_cast<float>(Size));
		return Brush;
	}

	bool FileExistsRel(const FString& Relative)
	{
		return !GIconDir.IsEmpty() && IFileManager::Get().FileExists(*(GIconDir / Relative));
	}

	bool ReadPngSizeFromFile(const FString& Path, FIntPoint& OutSize)
	{
		TUniquePtr<FArchive> Reader(IFileManager::Get().CreateFileReader(*Path));
		if (!Reader)
		{
			return false;
		}
		const int64 NumToRead = FMath::Min<int64>(24, Reader->TotalSize());
		TArray<uint8> Head;
		Head.SetNumUninitialized(static_cast<int32>(NumToRead));
		if (NumToRead > 0)
		{
			Reader->Serialize(Head.GetData(), NumToRead);
		}
		return InkFoldIcons::ReadPngSize(Head, OutSize);
	}

	void ApplyBrush(FSlateBrush& Target, InkFoldIcons::EIconSource Source, const FString& PngPath, const FString& SvgPath, UTexture2D* Texture, int32 Size)
	{
		const FVector2D Dimensions(static_cast<double>(Size), static_cast<double>(Size));
		switch (Source)
		{
		case InkFoldIcons::EIconSource::IconSet:
		{
			FSlateBrush Replacement;
			Replacement.SetResourceObject(Texture);
			Replacement.ImageSize = FVector2f(static_cast<float>(Size), static_cast<float>(Size));
			Replacement.DrawAs = ESlateBrushDrawType::Image;
			Target = Replacement;
			break;
		}
		case InkFoldIcons::EIconSource::Png:
			Target = FSlateImageBrush(PngPath, Dimensions);
			break;
		case InkFoldIcons::EIconSource::Svg:
			Target = FSlateVectorImageBrush(SvgPath, Dimensions);
			break;
		default:
		{
			FSlateBrush Blank;
			Blank.DrawAs = ESlateBrushDrawType::NoDrawType;
			Blank.ImageSize = FVector2f(static_cast<float>(Size), static_cast<float>(Size));
			Target = Blank;
			break;
		}
		}
	}

	void ResolveEntry(FIconEntry& Entry, const UInkFoldIconSet* IconSet)
	{
		const InkFoldIcons::FIconSpec& Spec = *Entry.Spec;
		const FString Stem = InkFoldIcons::FileStemFor(Spec);
		const FString Png1x = Stem + TEXT(".png");
		const FString Png2x = Stem + TEXT("@2x.png");
		const FString Svg = Stem + TEXT(".svg");

		const bool bHasPng1x = FileExistsRel(Png1x);
		const bool bHasPng2x = Spec.bHasLargeVariant && FileExistsRel(Png2x);
		const bool bHasSvg = FileExistsRel(Svg);

		UTexture2D* Texture = IconSet ? IconSet->FindTexture(FName(Spec.Id)) : nullptr;
		Entry.IconSetTexture = Texture;

		// The large brush uses the @2x file when it exists, else the 1x file (blurrier but never missing).
		const bool bAnyPng = bHasPng1x || bHasPng2x;
		Entry.Source = InkFoldIcons::ChooseSource(Texture != nullptr, bAnyPng, bHasSvg);

		Entry.PngPath1x = bHasPng1x ? (GIconDir / Png1x) : (bHasPng2x ? (GIconDir / Png2x) : FString());
		Entry.PngPath2x = bHasPng2x ? (GIconDir / Png2x) : Entry.PngPath1x;
		const FString SvgPath = GIconDir / Svg;

		if (Entry.Small)
		{
			ApplyBrush(*Entry.Small, Entry.Source, Entry.PngPath1x, SvgPath, Texture, Spec.Size);
		}
		if (Entry.Large)
		{
			ApplyBrush(*Entry.Large, Entry.Source, Entry.PngPath2x, SvgPath, Texture, Spec.Size * 2);
		}
	}
}

// H9b: re-resolves the tab brushes (PNG, then SVG, else none). Tabs never use the icon set (convention 38).
static void ResolveTabEntries()
{
	for (FTabEntry& TabEntry : GTabEntries)
	{
		const FString Stem = InkFoldTabIcons::FileStemFor(*TabEntry.Spec);
		const bool bPng = FileExistsRel(Stem + TEXT(".png"));
		const bool bSvg = FileExistsRel(Stem + TEXT(".svg"));
		const InkFoldIcons::EIconSource Source = InkFoldIcons::ChooseSource(false, bPng, bSvg);
		TabEntry.bHasSource = (Source != InkFoldIcons::EIconSource::None);
		if (TabEntry.Brush)
		{
			ApplyBrush(*TabEntry.Brush, Source, GIconDir / (Stem + TEXT(".png")), GIconDir / (Stem + TEXT(".svg")), nullptr, InkFoldTabIcons::IconSize);
		}
	}
}

FName FInkFoldStyle::GetStyleSetName()
{
	static const FName StyleName(TEXT("InkFoldStyle"));
	return StyleName;
}

void FInkFoldStyle::Initialize()
{
	if (GStyleSet.IsValid())
	{
		return;
	}

	GStyleSet = MakeShared<FSlateStyleSet>(GetStyleSetName());

	const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(InkFoldIcons::PluginName);
	if (Plugin.IsValid())
	{
		GIconDir = Plugin->GetBaseDir() / TEXT("Resources");
		GStyleSet->SetContentRoot(GIconDir);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[InkFoldTileMapEditor] Plugin '%s' not found by the plugin manager: icon files are not loaded (buttons stay text-only unless an icon set is assigned)."), InkFoldIcons::PluginName);
	}

	GEntries.Reset();
	GIndexById.Reset();
	GEntries.Reserve(InkFoldIcons::GetIconSpecs().Num());

	for (const InkFoldIcons::FIconSpec& Spec : InkFoldIcons::GetIconSpecs())
	{
		FIconEntry Entry;
		Entry.Spec = &Spec;

		const FString BaseName = InkFoldIcons::BrushNameFor(Spec);
		Entry.Small = MakeBlankBrush(Spec.Size);
		if (Spec.bHasLargeVariant)
		{
			Entry.Large = MakeBlankBrush(Spec.Size * 2);
			GStyleSet->Set(FName(*BaseName), Entry.Large);
			GStyleSet->Set(FName(*(BaseName + TEXT(".Small"))), Entry.Small);
		}
		else
		{
			GStyleSet->Set(FName(*BaseName), Entry.Small);
		}

		GIndexById.Add(FName(Spec.Id), GEntries.Num());
		GEntries.Add(MoveTemp(Entry));
	}

	GTabEntries.Reset();
	for (const InkFoldTabIcons::FTabIconSpec& TabSpec : InkFoldTabIcons::GetTabIconSpecs())
	{
		FTabEntry TabEntry;
		TabEntry.Spec = &TabSpec;
		TabEntry.Brush = MakeBlankBrush(InkFoldTabIcons::IconSize);
		GStyleSet->Set(FName(*InkFoldTabIcons::BrushNameFor(TabSpec)), TabEntry.Brush);
		GTabEntries.Add(MoveTemp(TabEntry));
	}

	FSlateStyleRegistry::RegisterSlateStyle(*GStyleSet);

	GIconCheckCommand = MakeUnique<FAutoConsoleCommand>(
		TEXT("InkFold.IconCheck"),
		TEXT("Lists InkFold icons that are missing or have the wrong size (Output Log)."),
		FConsoleCommandDelegate::CreateLambda([]() { FInkFoldStyle::RunIconCheck(true); }));

	Reload();
	RunIconCheck(false);
}

void FInkFoldStyle::Shutdown()
{
	GIconCheckCommand.Reset();
	GIconSetHold.Reset();
	GTabEntries.Reset();
	GEntries.Reset();
	GIndexById.Reset();

	if (GStyleSet.IsValid())
	{
		FSlateStyleRegistry::UnRegisterSlateStyle(*GStyleSet);
		GStyleSet.Reset();   // the style set deletes the brushes
	}
}

void FInkFoldStyle::Reload()
{
	if (!GStyleSet.IsValid())
	{
		return;
	}

	UInkFoldIconSet* IconSet = nullptr;
	if (const UInkFoldEditorSettings* Settings = GetDefault<UInkFoldEditorSettings>())
	{
		if (!Settings->IconSet.IsNull())
		{
			IconSet = Settings->IconSet.LoadSynchronous();
		}
	}
	GIconSetHold.Reset(IconSet);
	
	ResolveTabEntries();

	for (FIconEntry& Entry : GEntries)
	{
		ResolveEntry(Entry, IconSet);
	}
}

const FSlateBrush* FInkFoldStyle::GetIconBrush(const TCHAR* Id)
{
	if (!Id)
	{
		return nullptr;
	}
	if (const int32* Index = GIndexById.Find(FName(Id)))
	{
		const FIconEntry& Entry = GEntries[*Index];
		return (Entry.Source != InkFoldIcons::EIconSource::None) ? Entry.Small : nullptr;
	}
	return nullptr;
}

const FSlateBrush* FInkFoldStyle::GetLargeIconBrush(const TCHAR* Id)
{
	if (!Id)
	{
		return nullptr;
	}
	if (const int32* Index = GIndexById.Find(FName(Id)))
	{
		const FIconEntry& Entry = GEntries[*Index];
		if (Entry.Source == InkFoldIcons::EIconSource::None)
		{
			return nullptr;
		}
		return Entry.Large ? Entry.Large : Entry.Small;
	}
	return nullptr;
}

FSlateIcon FInkFoldStyle::GetTabIcon(const TCHAR* Id)
{
	const InkFoldTabIcons::FTabIconSpec* Spec = InkFoldTabIcons::FindTabSpec(Id);
	if (!Spec)
	{
		return FSlateIcon(FAppStyle::GetAppStyleSetName(), "LevelEditor.Tabs.Modes");
	}
	for (const FTabEntry& TabEntry : GTabEntries)
	{
		if (TabEntry.Spec == Spec && TabEntry.bHasSource)
		{
			return FSlateIcon(GetStyleSetName(), FName(*InkFoldTabIcons::BrushNameFor(*Spec)));
		}
	}
	return FSlateIcon(FAppStyle::GetAppStyleSetName(), FName(Spec->FallbackBrush));
}

const FSlateBrush* FInkFoldStyle::GetIconBrushOr(const TCHAR* Id, const FSlateBrush* Fallback)
{
	const FSlateBrush* Brush = GetIconBrush(Id);
	return Brush ? Brush : Fallback;
}

void FInkFoldStyle::RunIconCheck(bool bVerbose)
{
	int32 NumOk = 0;
	int32 NumMissing = 0;
	int32 NumProblems = 0;

	for (const FIconEntry& Entry : GEntries)
	{
		const InkFoldIcons::FIconSpec& Spec = *Entry.Spec;
		if (Entry.Source == InkFoldIcons::EIconSource::None)
		{
			++NumMissing;
			if (bVerbose)
			{
				UE_LOG(LogTemp, Display, TEXT("[InkFoldTileMapEditor] Icon check: '%s' has no icon (expected %s.png or .svg, %dx%d). The UI shows text."),
					Spec.Id, *InkFoldIcons::FileStemFor(Spec), Spec.Size, Spec.Size);
			}
			continue;
		}

		bool bOk = true;
		auto CheckPng = [&](const FString& Path, int32 ExpectedSize)
		{
			if (Path.IsEmpty())
			{
				return;
			}
			FIntPoint Actual = FIntPoint::ZeroValue;
			const bool bKnown = ReadPngSizeFromFile(Path, Actual);
			// H9e: a PNG at 2x the expected size is fine (32x32 art drawn at 0.5x); anything else still reports.
			const bool bAccepted = bKnown && InkFoldIcons::IsAcceptedPngSize(Actual, ExpectedSize);
			const InkFoldIcons::EFileCheck Result = InkFoldIcons::CheckFile(bAccepted ? Actual : FIntPoint(ExpectedSize, ExpectedSize), true, bKnown, Actual);			
			if (Result == InkFoldIcons::EFileCheck::WrongSize)
			{
				bOk = false;
				UE_LOG(LogTemp, Warning, TEXT("[InkFoldTileMapEditor] Icon check: '%s' is %dx%d, expected %dx%d (%s)."),
					Spec.Id, Actual.X, Actual.Y, ExpectedSize, ExpectedSize, *Path);
			}
			else if (Result == InkFoldIcons::EFileCheck::Unreadable)
			{
				bOk = false;
				UE_LOG(LogTemp, Warning, TEXT("[InkFoldTileMapEditor] Icon check: '%s' is not a readable PNG (%s)."), Spec.Id, *Path);
			}
		};

		if (Entry.Source == InkFoldIcons::EIconSource::Png)
		{
			CheckPng(Entry.PngPath1x, Spec.Size);
			if (Entry.Large && Entry.PngPath2x != Entry.PngPath1x)
			{
				CheckPng(Entry.PngPath2x, Spec.Size * 2);
			}
		}
		else if (Entry.Source == InkFoldIcons::EIconSource::IconSet)
		{
			if (const UTexture2D* Texture = Entry.IconSetTexture.Get())
			{
				const FIntPoint Actual = Texture->GetImportedSize();
				const bool bMatches = (Actual == FIntPoint(Spec.Size, Spec.Size)) || (Actual == FIntPoint(Spec.Size * 2, Spec.Size * 2));
				if (!bMatches)
				{
					bOk = false;
					UE_LOG(LogTemp, Warning, TEXT("[InkFoldTileMapEditor] Icon check: icon set texture '%s' is %dx%d, expected %dx%d or %dx%d."),
						Spec.Id, Actual.X, Actual.Y, Spec.Size, Spec.Size, Spec.Size * 2, Spec.Size * 2);
				}
				if (Texture->Filter != TF_Nearest)
				{
					bOk = false;
					UE_LOG(LogTemp, Warning, TEXT("[InkFoldTileMapEditor] Icon check: icon set texture '%s' is not Filter = Nearest (pixel art will blur)."), Spec.Id);
				}
			}
		}

		NumProblems += bOk ? 0 : 1;
		NumOk += bOk ? 1 : 0;
	}

	UE_LOG(LogTemp, Display, TEXT("[InkFoldTileMapEditor] Icon check: %d ok, %d with problems, %d missing (of %d). Run InkFold.IconCheck for the list."),
		NumOk, NumProblems, NumMissing, GEntries.Num());
}
