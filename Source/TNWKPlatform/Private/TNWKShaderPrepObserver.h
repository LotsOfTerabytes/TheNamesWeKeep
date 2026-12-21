#pragma once

#include "Containers/Ticker.h"
#include "Delegates/IDelegateInstance.h"

// Development diagnostics. Implemented with RenderCore only in the Development target.
class FTNWKShaderPrepObserver final
{
public:
    void Start();
    void Stop();

private:
    FDelegateHandle Open;
    FDelegateHandle Begin;
    FDelegateHandle Complete;
    FDelegateHandle Close;
    FTSTicker::FDelegateHandle Tick;
};
