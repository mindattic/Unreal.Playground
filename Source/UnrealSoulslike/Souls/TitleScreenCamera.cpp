#include "TitleScreenCamera.h"
#include "SoulslikeData.h"

ATitleScreenCamera::ATitleScreenCamera()
{
	PrimaryActorTick.bCanEverTick = true;
}

void ATitleScreenCamera::BeginPlay()
{
	Super::BeginPlay();
	if (OrbitCenter.IsZero())
	{
		OrbitCenter = FHebridesTerrain::Get().ToWorld(FVector2D(0.5f, 0.5f));
	}
}

void ATitleScreenCamera::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ElapsedTime += DeltaSeconds;
	const float Angle = 2.f * PI * ElapsedTime / OrbitDuration;
	const FVector Location = OrbitCenter + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * OrbitRadius + FVector::UpVector * OrbitHeight;
	SetActorLocation(Location);
	SetActorRotation(FRotationMatrix::MakeFromX(OrbitCenter - Location).Rotator());
}
