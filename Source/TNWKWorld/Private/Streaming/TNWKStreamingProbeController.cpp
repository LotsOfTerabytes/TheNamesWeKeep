#include "Streaming/TNWKStreamingProbeController.h"
#include "Streaming/TNWKStreamingSourceComponent.h"

ATNWKStreamingProbeController::ATNWKStreamingProbeController()
{
    StreamingSource = CreateDefaultSubobject<UTNWKStreamingSourceComponent>(TEXT("StreamingSource"));
}
