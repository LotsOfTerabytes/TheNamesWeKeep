// The Names We Keep: unofficial fan concept. Original work.

#include "Interaction/TNWKInteractionSettings.h"
#include "Interaction/TNWKVerbTable.h"

UTNWKInteractionSettings::UTNWKInteractionSettings()
{
    CategoryName = TEXT("Game");
    SectionName = TEXT("TNWK Interaction");
}

UTNWKVerbTable* UTNWKInteractionSettings::LoadVerbTable()
{
    const UTNWKInteractionSettings* Settings = GetDefault<UTNWKInteractionSettings>();
    if (!Settings || Settings->VerbTable.IsNull())
    {
        return nullptr;
    }
    // A small asset loaded once per session; later calls return the resident object.
    return Settings->VerbTable.LoadSynchronous();
}
