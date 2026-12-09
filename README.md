# Advanced Tile Map Editor

An Aseprite-style tile map editor for Unreal Engine 5.7's **Paper2D** tile maps. It opens in its own editor window, next to (not instead of) Epic's stock Tile Map editor, and adds selection tools, shape tools, a clipboard, layer roles, layer locks, Find & Replace, a map health check and a set of view aids.

Free and open source. Not sold, not on any marketplace.

## Requirements

- Unreal Engine **5.7**
- The engine's **Paper2D** plugin enabled in your project
- A C++ project (the plugin is built from source) and Visual Studio set up for Unreal development

## Install

1. Copy the plugin folder to `<YourProject>/Plugins/InkFoldTileMapEditor/` (it contains `Source/`, `Resources/` and the `.uplugin`).
2. Make sure Paper2D is enabled for the project (Edit > Plugins), and that the `.uplugin` file lists Paper2D as a dependency.
3. Close the editor, regenerate project files, and do a **full build**. Do not use Live Coding with this plugin.
4. Open the project. In the Content Browser, right-click a **Tile Map** asset and choose **Edit with InkFold**.

## What it does

- **Tools:** Paint, Erase, Fill, Pick, Move, rectangle and ellipse Marquee, Magic Wand, Line, Rectangle, Oval.
- **Selection** that is persistent and undoable, with Add / Subtract / Intersect combine modes.
- **Clipboard:** copy, cut, floating paste, flip and rotate, arrow-key nudge.
- **Layers:** your own layer list with roles, per-window locks, dimming of non-selected layers, and layer keyboard shortcuts. Standard role layers can be created with **Ensure Default Layers**.
- **Find & Replace tile** with tile previews.
- **Map Doctor:** a read-only check for common map problems.
- **View aids:** chunk guides, frame map / selection, a reference image (remembered per map), and a collision overlay.
- **Tile tags:** a tag per tile, stored on the tile set, with select-by-tag.
- **Preferences** (Editor Preferences > Plugins > InkFold Tile Map Editor) and replaceable icons.

Every edit is a single undo step. The plugin never modifies engine or Paper2D source.

See [docs/UserGuide.md](docs/UserGuide.md) for how to use it.

## Quick hotkeys (while the InkFold viewport has focus)

| Key | Action |
|---|---|
| B / E / G / I | Paint / Erase / Fill / Pick |
| M / Shift+M / W | Marquee / Ellipse marquee / Magic Wand |
| L / U / Shift+U | Line / Rectangle / Oval |
| V | Move |
| Ctrl+C / Ctrl+X / Ctrl+V | Copy / Cut / Paste |
| Ctrl+D / Ctrl+A / Ctrl+Shift+I | Deselect / Select all / Invert |
| Delete or Backspace | Clear selected tiles |
| Shift+H / Shift+V / Z / Shift+Z | Flip H / Flip V / Rotate CW / Rotate CCW |
| Arrow keys | Move the selected tiles by one tile |
| Home / F | Frame the map / the selection |
| `]` `[` / Ctrl+`]` Ctrl+`[` / K | Select layer above, below / move layer up, down / lock layer |
| Esc | Cancel paste or drag, otherwise deselect |

## Known limits

- Orthogonal tile maps only (other projections are refused with a message).
- The tile palette assumes the tile set's tile size equals the map's tile size.
- Layer locks, dimming, guides, the reference image, the collision overlay and the selection are editor state: they are not saved into the tile map. (The reference image is remembered per map in your user settings.)
- Edits do not refresh collision or navigation data beyond what the engine does on a tile map change.
- Cooked / packaged builds that use the plugin's layer type (`UInkFoldTileLayer`) and icon set have not been tested.
- Tile tags are stored in the tile set asset, so save the tile set after tagging.

## Project layout

- `Source/InkFoldTileMap/`: runtime module. Holds anything saved into assets (`UInkFoldTileLayer`, layer roles, `UInkFoldIconSet`).
- `Source/InkFoldTileMapEditor/`: editor module. The window, tools, UI and settings.
- `Resources/Icons/`: icon files (see the user guide for how to replace them).

Automation tests: in the editor console run `Automation RunTests InkFold`.

## License

To be added by the repository owner (no license has been chosen yet).
