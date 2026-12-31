#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "SimReadyBakingLibrary.generated.h"

class UStaticMesh;
class UPhysicalMaterial;
class UBlueprint;

// Only called on newly created assets. No generated Blueprint calls into this class.
UCLASS()
class USimReadyBakingLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category="SimReady|Editor")
    static int32 StripUsdUserData(UObject* NewAsset);

    UFUNCTION(BlueprintCallable, Category="SimReady|Editor")
    static bool ConfigureBody(UStaticMesh* Mesh, UPhysicalMaterial* Surface, UBlueprint* ActorAsset,
                              float MassKg, FVector CenterCm, FVector MomentsKgCm2, float InnerRadiusCm);
};
