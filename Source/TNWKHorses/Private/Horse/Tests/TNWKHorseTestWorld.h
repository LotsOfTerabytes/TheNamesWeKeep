#pragma once

// A bare game world with solid ground for tests that need real character movement: no map, no game instance (so no
// story, save or platform subsystem starts), no rendering.

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/WorldSettings.h"

struct FTNWKHorseTestWorld
{
    static constexpr float Step = 1.0f / 30.0f;

    UWorld* World = nullptr;

    FTNWKHorseTestWorld()
    {
        FrameCounter = GFrameCounter;
        World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("TNWKHorseTestWorld"));
        FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
        Context.SetCurrentWorld(World);
        World->InitializeActorsForPlay(FURL());
        World->BeginPlay();
        World->GetWorldSettings()->NotifyBeginPlay(); // With no game mode, nobody else starts the actors.
        AddBox(FVector(0.0, 0.0, -50.0), FVector(100000.0, 100000.0, 50.0));
        Run(0.1f);
    }

    ~FTNWKHorseTestWorld()
    {
        World->EndPlay(EEndPlayReason::Quit);
        GEngine->DestroyWorldContext(World);
        World->DestroyWorld(false);
        GFrameCounter = FrameCounter;
    }

    FTNWKHorseTestWorld(const FTNWKHorseTestWorld&) = delete;
    FTNWKHorseTestWorld& operator=(const FTNWKHorseTestWorld&) = delete;

    /** A solid box by centre and half size, in centimetres. Ground is at height 0. */
    AActor* AddBox(const FVector& Centre, const FVector& Extent, const FRotator& Rotation = FRotator::ZeroRotator)
    {
        AActor* Actor = World->SpawnActor<AActor>();
        UBoxComponent* Box = NewObject<UBoxComponent>(Actor);
        Box->InitBoxExtent(Extent);
        Box->SetCollisionProfileName(TEXT("BlockAll"));
        Actor->SetRootComponent(Box);
        Box->SetWorldLocationAndRotation(Centre, Rotation);
        Box->RegisterComponent();
        return Actor;
    }

    void Tick()
    {
        World->Tick(LEVELTICK_All, Step);
        ++GFrameCounter;
    }

    void Run(float Seconds)
    {
        for (float Time = 0.0f; Time < Seconds; Time += Step)
        {
            Tick();
        }
    }

private:
    uint64 FrameCounter = 0;
};

#endif
