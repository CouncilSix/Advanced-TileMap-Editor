// InkFold. All Rights Reserved.

#include "InkFoldIconSet.h"

#include "Engine/Texture2D.h"
#include "UObject/UnrealType.h"

UTexture2D* UInkFoldIconSet::FindTexture(FName Id) const
{
	const FObjectProperty* Property = CastField<FObjectProperty>(GetClass()->FindPropertyByName(Id));
	if (!Property)
	{
		return nullptr;
	}
	return Cast<UTexture2D>(Property->GetObjectPropertyValue_InContainer(this));
}
