// InkFold. All Rights Reserved.

#include "InkFoldTileMapEditor.h"
#include "InkFoldContentBrowserExtensions.h"
#include "InkFoldEdMode.h"
#include "InkFoldStyle.h"

#include "Modules/ModuleManager.h"

void FInkFoldTileMapEditorModule::StartupModule()
{
	// H6: tool icons (a Slate style set). Must exist before any command icon is resolved.
	FInkFoldStyle::Initialize();

	// Content Browser actions: "Ensure Default Layers" and "Edit with InkFold".
	FInkFoldContentBrowserExtensions::Register();

	// Our editing mode. The editor window also calls this before activating the mode, so a Live Coding
	// patch (which does not re-run StartupModule) cannot leave the mode unregistered.
	FInkFoldEdMode::EnsureRegistered();
}

void FInkFoldTileMapEditorModule::ShutdownModule()
{
	FInkFoldEdMode::Unregister();

	FInkFoldContentBrowserExtensions::Unregister();

	FInkFoldStyle::Shutdown();
}

IMPLEMENT_MODULE(FInkFoldTileMapEditorModule, InkFoldTileMapEditor)
