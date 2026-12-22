// The Names We Keep: unofficial fan concept. Builds the early playable's TEMP surfaces from arithmetic: two grain maps and one material.
//   UnrealEditor-Cmd TheNamesWeKeep.uproject -run=TNWKGreyMaterials -unattended -nullrhi

#pragma once

#include "Commandlets/Commandlet.h"
#include "TNWKGreyMaterialsCommandlet.generated.h"

UCLASS()
class UTNWKGreyMaterialsCommandlet : public UCommandlet
{
    GENERATED_BODY()

public:
    virtual int32 Main(const FString& Params) override;
};
