using UnrealBuildTool;

// Runtime module: holds the data types saved into tile map assets
// (UInkFoldTileLayer, EInkFoldTileLayerRole). They must live in a Runtime
// module, not the Editor module, or cooked/packaged builds cannot load any
// asset that contains them.
public class InkFoldTileMap : ModuleRules
{
	public InkFoldTileMap(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"Paper2D"
		});
	}
}
