// InkFold. All Rights Reserved.
//
// Standard tile map layer roles. A fixed set of layer responsibilities used across every tile map:
// Background, BelowGround, Ground, Ground_Decor, Foliage, Shadows, Walls, Wall_Decor, Overhead, Markers.
// Systems such as marker-layer spawning and always-on-top Overhead handling key off the role instead
// of matching layer names as strings.
#pragma once

#include "CoreMinimal.h"
#include "InkFoldTileLayerRole.generated.h"

UENUM(BlueprintType)
enum class EInkFoldTileLayerRole : uint8
{
	// Layer wasn't created by EnsureDefaultLayers() and has no assigned
	// role - e.g. a one-off layer a designer added by hand through the
	// stock Tile Map editor. Not an error state, just "unclassified."
	None			UMETA(DisplayName = "None / Unassigned"),

	Overhead,		// duplicated onto its own always-on-top overlay via SetLayerAlwaysOnTop
	Markers,
	Shadows,
	WallDecor,		// wall-attached dressing (torches, vines) - optional second spawn-marker source
	Walls,
	Foliage,
	GroundDecor,	// ground-level dressing (grass, debris) - default spawn-marker source
	Ground,			// walkable floor
	BelowGround,	// water, cliff detail - sits below the walkable floor
	Background
};