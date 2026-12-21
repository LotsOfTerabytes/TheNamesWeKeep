#pragma once

#include "Kismet/BlueprintFunctionLibrary.h"
#include "TNWKValleyAuthoring.generated.h"

class UHLODLayer;
class UWorld;

UCLASS()
class TNWKWORLD_API UTNWKValleyAuthoring final : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:
    /** Configures a newly created prototype world in the editor. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Valley Authoring")
    static bool ConfigureProxyPartition(UWorld* World, UHLODLayer* Merged, UHLODLayer* Distant);
};
