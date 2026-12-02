#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraActor.h"
#include "TitleScreenCamera.generated.h"

// The title screen's flyover (UNR-T142/T186): a slow orbit around the island, used as the view target
// while the title screen shows.
UCLASS()
class UNREALSOULSLIKE_API ATitleScreenCamera : public ACameraActor
{
	GENERATED_BODY()

public:
	ATitleScreenCamera();

	// Orbit centre in world space; FVector::ZeroVector (the default) means "use the island centre",
	// resolved from FHebridesTerrain at BeginPlay.
	UPROPERTY(EditAnywhere, Category = "TitleScreen")
	FVector OrbitCenter = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, Category = "TitleScreen")
	float OrbitRadius = 6000.f;

	UPROPERTY(EditAnywhere, Category = "TitleScreen")
	float OrbitHeight = 2200.f;

	// Seconds for one full revolution.
	UPROPERTY(EditAnywhere, Category = "TitleScreen")
	float OrbitDuration = 45.f;

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	float ElapsedTime = 0.f;
};
