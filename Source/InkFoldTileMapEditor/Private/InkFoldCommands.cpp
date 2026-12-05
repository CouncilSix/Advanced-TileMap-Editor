// InkFold. All Rights Reserved.

#include "InkFoldCommands.h"

#include "InputCoreTypes.h"

#define LOCTEXT_NAMESPACE "InkFoldCommands"

void FInkFoldCommands::RegisterCommands()
{
	UI_COMMAND(SelectPaintTool,      "Paint", "Paint the selected tiles (B)",                    EUserInterfaceActionType::RadioButton, FInputChord(EKeys::B));
	UI_COMMAND(SelectEraseTool,      "Erase", "Erase tiles (E)",                                 EUserInterfaceActionType::RadioButton, FInputChord(EKeys::E));
	UI_COMMAND(SelectFillTool,       "Fill",  "Fill a contiguous area with the selected tiles (G)", EUserInterfaceActionType::RadioButton, FInputChord(EKeys::G));
	UI_COMMAND(SelectEyeDropperTool, "Pick",  "Pick a tile from the map as the brush (I)",       EUserInterfaceActionType::RadioButton, FInputChord(EKeys::I));
	UI_COMMAND(SelectMoveTool, "Move", "Move the selected tiles (V). Press inside the selection and drag; Esc cancels.", EUserInterfaceActionType::RadioButton, FInputChord(EKeys::V));


	UI_COMMAND(SelectMarqueeRectTool,    "Marquee", "Select a rectangle of tiles (M). Shift adds, Alt subtracts, Ctrl intersects.", EUserInterfaceActionType::RadioButton, FInputChord(EKeys::M));
	UI_COMMAND(SelectMarqueeEllipseTool, "Ellipse", "Select an ellipse of tiles (Shift+M)",                                         EUserInterfaceActionType::RadioButton, FInputChord(EKeys::M, EModifierKey::Shift));
	UI_COMMAND(SelectWandTool,           "Wand",    "Select matching tiles (W). Click a tile to select all connected tiles like it.", EUserInterfaceActionType::RadioButton, FInputChord(EKeys::W));
	UI_COMMAND(SelectLineTool, "Line", "Draw a line (L). While dragging: Shift snaps to 45 degrees, Alt draws from the centre.", EUserInterfaceActionType::RadioButton, FInputChord(EKeys::L));
	UI_COMMAND(SelectRectangleTool, "Rect", "Draw a rectangle (U). While dragging: Shift = square, Alt = from the centre.", EUserInterfaceActionType::RadioButton, FInputChord(EKeys::U));
	UI_COMMAND(SelectOvalTool, "Oval", "Draw an oval (Shift+U). While dragging: Shift = circle, Alt = from the centre.", EUserInterfaceActionType::RadioButton, FInputChord(EKeys::U, EModifierKey::Shift));
}

#undef LOCTEXT_NAMESPACE
