// The Names We Keep: unofficial fan concept. Original work.

#include "Interaction/TNWKInteractor.h"

FTNWKInteractorContext ITNWKInteractor::MakeContext(UObject* Self)
{
    FTNWKInteractorContext Context;
    Context.Interactor = Self;
    if (const ITNWKInteractor* Interactor = Cast<ITNWKInteractor>(Self))
    {
        Context.Kind = Interactor->GetInteractorKind();
        Context.Hold = Interactor->GetHoldSettings();
        Context.Hold.HoldSeconds = TNWKInteraction::ClampHoldSeconds(Context.Hold.HoldSeconds);
    }
    return Context;
}
