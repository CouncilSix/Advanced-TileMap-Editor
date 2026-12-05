// InkFold. All Rights Reserved.

#include "InkFoldContentBrowserExtensions.h"

#include "InkFoldTileMapEditorUtils.h"
#include "InkFoldTileMapAssetEditor.h"
#include "ContentBrowserModule.h"
#include "IContentBrowserSingleton.h"
#include "PaperTileMap.h"
#include "AssetRegistry/AssetData.h"
#include "Framework/MultiBox/MultiBoxExtender.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "Framework/Commands/UIAction.h"
#include "HAL/IConsoleManager.h"
#include "Modules/ModuleManager.h"

#define LOCTEXT_NAMESPACE "InkFoldTileMapEditor"

FDelegateHandle FInkFoldContentBrowserExtensions::ContentBrowserExtenderDelegateHandle;
TUniquePtr<FAutoConsoleCommand> FInkFoldContentBrowserExtensions::EnsureDefaultLayersCommand;

namespace
{
	bool IsTileMapAsset(const FAssetData& Asset)
	{
		return Asset.AssetClassPath == UPaperTileMap::StaticClass()->GetClassPathName();
	}
}

void FInkFoldContentBrowserExtensions::Register()
{
	// Entry point 1: Content Browser context menu.
	FContentBrowserModule& ContentBrowserModule = FModuleManager::LoadModuleChecked<FContentBrowserModule>(TEXT("ContentBrowser"));
	TArray<FContentBrowserMenuExtender_SelectedAssets>& MenuExtenders = ContentBrowserModule.GetAllAssetViewContextMenuExtenders();

	MenuExtenders.Add(FContentBrowserMenuExtender_SelectedAssets::CreateStatic(
		&FInkFoldContentBrowserExtensions::OnExtendContentBrowserAssetSelectionMenu));
	ContentBrowserExtenderDelegateHandle = MenuExtenders.Last().GetHandle();

	// Entry point 2: console command, independent of any menu hook.
	EnsureDefaultLayersCommand = MakeUnique<FAutoConsoleCommand>(
		TEXT("InkFold.EnsureDefaultLayers"),
		TEXT("Adds any missing InkFold default layers to the Tile Map assets selected in the Content Browser."),
		FConsoleCommandDelegate::CreateStatic(&FInkFoldContentBrowserExtensions::ExecuteFromContentBrowserSelection));
}

void FInkFoldContentBrowserExtensions::Unregister()
{
	EnsureDefaultLayersCommand.Reset();

	// ContentBrowser may already be unloaded during shutdown.
	if (FModuleManager::Get().IsModuleLoaded(TEXT("ContentBrowser")))
	{
		FContentBrowserModule& ContentBrowserModule = FModuleManager::GetModuleChecked<FContentBrowserModule>(TEXT("ContentBrowser"));
		TArray<FContentBrowserMenuExtender_SelectedAssets>& MenuExtenders = ContentBrowserModule.GetAllAssetViewContextMenuExtenders();

		MenuExtenders.RemoveAll([](const FContentBrowserMenuExtender_SelectedAssets& Delegate)
			{
				return Delegate.GetHandle() == FInkFoldContentBrowserExtensions::ContentBrowserExtenderDelegateHandle;
			});
	}

	ContentBrowserExtenderDelegateHandle.Reset();
}

TSharedRef<FExtender> FInkFoldContentBrowserExtensions::OnExtendContentBrowserAssetSelectionMenu(const TArray<FAssetData>& SelectedAssets)
{
	TSharedRef<FExtender> Extender = MakeShared<FExtender>();

	// Offer the actions when at least one selected asset is a Tile Map;
	// the Execute functions filter per asset anyway.
	bool bHasTileMap = false;
	for (const FAssetData& Asset : SelectedAssets)
	{
		if (IsTileMapAsset(Asset))
		{
			bHasTileMap = true;
			break;
		}
	}

	if (!bHasTileMap)
	{
		return Extender;
	}

	// "CommonAssetActions" is confirmed to work on 5.7 (the Ensure Default Layers entry appears).
	Extender->AddMenuExtension(
		"CommonAssetActions",
		EExtensionHook::After,
		nullptr,
		FMenuExtensionDelegate::CreateLambda([SelectedAssets](FMenuBuilder& MenuBuilder)
			{
				MenuBuilder.AddMenuEntry(
					LOCTEXT("EditWithInkFold_Label", "Edit with InkFold"),
					LOCTEXT("EditWithInkFold_Tooltip",
						"Opens this Tile Map in the InkFold Tile Map editor. Closes the stock Tile Map "
						"editor on the same asset if it is open."),
					FSlateIcon(),
					FUIAction(FExecuteAction::CreateStatic(
						&FInkFoldContentBrowserExtensions::ExecuteOpenInInkFoldEditor, SelectedAssets))
				);

				MenuBuilder.AddMenuEntry(
					LOCTEXT("EnsureDefaultLayers_Label", "Ensure Default Layers"),
					LOCTEXT("EnsureDefaultLayers_Tooltip",
						"Adds any of InkFold's standard role layers (Markers, Overhead, Wall_Decor, Walls, "
						"Shadows, Foliage, Ground_Decor, Ground, BelowGround, Background) this Tile Map is "
						"missing. Layers are matched by name: an existing layer with a default name is kept "
						"(a plain layer is converted to the InkFold type, keeping its tiles). Safe to run repeatedly."),
					FSlateIcon(),
					FUIAction(FExecuteAction::CreateStatic(
						&FInkFoldContentBrowserExtensions::ExecuteEnsureDefaultLayers, SelectedAssets))
				);
			})
	);

	return Extender;
}

void FInkFoldContentBrowserExtensions::ExecuteEnsureDefaultLayers(TArray<FAssetData> SelectedAssets)
{
	int32 NumChanged = 0;
	int32 NumAlreadyComplete = 0;

	for (const FAssetData& AssetData : SelectedAssets)
	{
		if (!IsTileMapAsset(AssetData))
		{
			continue;
		}

		if (UPaperTileMap* TileMap = Cast<UPaperTileMap>(AssetData.GetAsset()))
		{
			if (FInkFoldTileMapEditorUtils::EnsureDefaultLayersOnAsset(TileMap))
			{
				++NumChanged;
			}
			else
			{
				++NumAlreadyComplete;
			}
		}
	}

	UE_LOG(LogTemp, Display, TEXT("[InkFoldTileMapEditor] Ensure Default Layers: %d asset(s) updated, %d already complete."),
		NumChanged, NumAlreadyComplete);
}

void FInkFoldContentBrowserExtensions::ExecuteOpenInInkFoldEditor(TArray<FAssetData> SelectedAssets)
{
	for (const FAssetData& AssetData : SelectedAssets)
	{
		if (!IsTileMapAsset(AssetData))
		{
			continue;
		}

		if (UPaperTileMap* TileMap = Cast<UPaperTileMap>(AssetData.GetAsset()))
		{
			FInkFoldTileMapEditor::OpenForAsset(TileMap);
		}
	}
}

void FInkFoldContentBrowserExtensions::ExecuteFromContentBrowserSelection()
{
	// In UE 5.7 FContentBrowserModule::Get() is a non-static member, so go through the module instance.
	FContentBrowserModule& ContentBrowserModule = FModuleManager::LoadModuleChecked<FContentBrowserModule>(TEXT("ContentBrowser"));

	TArray<FAssetData> SelectedAssets;
	ContentBrowserModule.Get().GetSelectedAssets(SelectedAssets);

	if (SelectedAssets.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("[InkFoldTileMapEditor] InkFold.EnsureDefaultLayers: no assets selected in the Content Browser."));
		return;
	}

	ExecuteEnsureDefaultLayers(MoveTemp(SelectedAssets));
}

#undef LOCTEXT_NAMESPACE
