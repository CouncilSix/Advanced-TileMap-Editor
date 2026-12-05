// InkFold. All Rights Reserved.
//
// Content Browser actions for UPaperTileMap assets. Entry points, all module-private
// (registered/unregistered from the editor module):
//   1. Right-click "Ensure Default Layers"  (also console command InkFold.EnsureDefaultLayers,
//      which runs on the assets selected in the Content Browser and needs no menu hook).
//   2. Right-click "Edit with InkFold": opens the InkFold Tile Map editor window.

#pragma once

#include "CoreMinimal.h"
#include "Delegates/IDelegateInstance.h"
#include "Templates/UniquePtr.h"

struct FAssetData;
class FExtender;
class FAutoConsoleCommand;

class FInkFoldContentBrowserExtensions
{
public:
	static void Register();
	static void Unregister();

private:
	static TSharedRef<FExtender> OnExtendContentBrowserAssetSelectionMenu(const TArray<FAssetData>& SelectedAssets);
	static void ExecuteEnsureDefaultLayers(TArray<FAssetData> SelectedAssets);
	static void ExecuteOpenInInkFoldEditor(TArray<FAssetData> SelectedAssets);
	static void ExecuteFromContentBrowserSelection();

	/** Handle of the one extender delegate we added, so Unregister() removes only ours. */
	static FDelegateHandle ContentBrowserExtenderDelegateHandle;

	static TUniquePtr<FAutoConsoleCommand> EnsureDefaultLayersCommand;
};
