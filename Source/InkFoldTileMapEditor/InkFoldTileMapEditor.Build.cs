using UnrealBuildTool;

public class InkFoldTileMapEditor : ModuleRules
{
	public InkFoldTileMapEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"Paper2D",
			"InkFoldTileMap",
			"RenderCore",
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Slate",
			"SlateCore",
			"InputCore",
			"UnrealEd",         // FAssetEditorToolkit, SEditorViewport, FEditorViewportClient, FScopedTransaction
			"EditorFramework",  // toolkit host/manager types (FToolkitManager is EDITORFRAMEWORK_API)
			"PropertyEditor",   // FPropertyEditorModule / IDetailsView for the Details tab
			"AssetRegistry",    // FAssetData
			"ContentBrowser",   // FContentBrowserModule
			"DeveloperSettings",// H5: UDeveloperSettings (Editor Preferences page)  [U: module name]
			"Projects"          // H6: IPluginManager (finds <Plugin>/Resources for the icons)  [U: module name]
		});
	}
}
