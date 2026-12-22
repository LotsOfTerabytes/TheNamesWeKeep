// The Names We Keep: unofficial fan concept. Turns the scratch voices in Saved/Voices/lines into TEMP_ sound assets the line database finds by name.
//   UnrealEditor-Cmd TheNamesWeKeep.uproject -run=TNWKImportVoices -unattended -nullrhi

#pragma once

#include "Commandlets/Commandlet.h"
#include "TNWKImportVoicesCommandlet.generated.h"

UCLASS()
class UTNWKImportVoicesCommandlet : public UCommandlet
{
    GENERATED_BODY()

public:
    virtual int32 Main(const FString& Params) override;
};
