// InkFold. All Rights Reserved.
//
// The one module class for the editor module. Additive only: this must
// never modify Unreal Engine or Paper2D source.

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleInterface.h"


class FInkFoldTileMapEditorModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
};
