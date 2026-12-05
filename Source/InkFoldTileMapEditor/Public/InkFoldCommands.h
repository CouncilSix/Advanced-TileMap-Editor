// InkFold. All Rights Reserved.
//
// Commands for the InkFold Tile Map editor window. Toolbar buttons, menus and hotkeys all go through
// these; nothing wires a widget directly to a tool.

#pragma once

#include "CoreMinimal.h"
#include "Framework/Commands/Commands.h"
#include "InkFoldStyle.h"
#include "Styling/AppStyle.h"

class FInkFoldCommands : public TCommands<FInkFoldCommands>
{
public:
	FInkFoldCommands()
		: TCommands<FInkFoldCommands>(
			TEXT("InkFoldTileMapEditor"),                                         // context name
			NSLOCTEXT("Contexts", "InkFoldTileMapEditor", "InkFold Tile Map Editor"),
			NAME_None,
			FInkFoldStyle::GetStyleSetName())
	{
	}

	virtual void RegisterCommands() override;

	TSharedPtr<FUICommandInfo> SelectPaintTool;
	TSharedPtr<FUICommandInfo> SelectEraseTool;
	TSharedPtr<FUICommandInfo> SelectFillTool;
	TSharedPtr<FUICommandInfo> SelectEyeDropperTool;
	TSharedPtr<FUICommandInfo> SelectMoveTool;

	// Selection tools (Phase D)
	TSharedPtr<FUICommandInfo> SelectMarqueeRectTool;
	TSharedPtr<FUICommandInfo> SelectMarqueeEllipseTool;
	TSharedPtr<FUICommandInfo> SelectWandTool;
	// Shape tools (Phase E)
	TSharedPtr<FUICommandInfo> SelectLineTool;
	TSharedPtr<FUICommandInfo> SelectRectangleTool;
	TSharedPtr<FUICommandInfo> SelectOvalTool;
};
