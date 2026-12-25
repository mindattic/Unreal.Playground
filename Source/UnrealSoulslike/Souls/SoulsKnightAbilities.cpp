// ASoulsKnight's traversal and set-piece abilities: the grapple (to ledges, reeling foes in, reeling
// yourself to big ones), bracing against pouncing foes and impaling them, the enemies' pounce,
// swimming, and the fear/shock that ambushes inflict.
#include "SoulsKnight.h"
#include "SoulsEnemy.h"
#include "GrapplePoint.h"
#include "SoulsTorch.h"
#include "SoulsWallRun.h"
#include "UnrealSoulslike.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "Components/ShadowMergeComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PhysicsVolume.h"
#include "TimerManager.h"

namespace
{
	const FName AbilityOffHand(TEXT("hand_l"));
	// The grapple's poses (UNR-T45): fractions of clips the knight already has. AM_GuardBreak's off arm flies
	// back and sweeps round to the front (the throw), and its first moments rock the body back off an
	// outstretched arm (the heave on the line). AM_Throw holds the off arm straight out along the line.
	// AM_Heal's off hand is up at head height, then comes down to the hip.
	constexpr float AbilityThrowFrom = 0.1f;
	constexpr float AbilityCastPose = 0.4f;
	constexpr float AbilityHeaveTaut = 0.08f;
	constexpr float AbilityHeaveFull = 0.25f;
	constexpr float AbilityHaulArmUp = 0.35f;
	constexpr float AbilityHaulArmDown = 0.85f;
	constexpr float AbilityThrowNoClip = 0.2f;       // the throw's length with no clip to time it by
	constexpr float AbilityBeatLimit = 3.f;          // no beat lasts this long: a stuck one is let go
	constexpr float AbilityReelFoeSpeed = 1.15f;     // a foe comes in this much faster than you go out
	constexpr float AbilityFoeReach = 250.f;         // closer than this to the big one, the leap connects
	constexpr float AbilityLaunchUp = 1250.f;        // flung up and over the ledge on arrival...
	constexpr float AbilityLaunchForward = 700.f;    // ...and on past it
	constexpr float AbilityGlideSpeed = 1150.f;      // gliding: forward speed
	constexpr float AbilityGlideSink = 230.f;        // gliding: the most it sinks per second
	constexpr float AbilityGlideTurn = 120.f;        // gliding: degrees a second it banks round
	constexpr float AbilityPounceWindup = 0.6f;
	constexpr float AbilityPounceFlight = 0.75f;
}

bool ASoulsKnight::IsSwimming() const
{
	return GetCharacterMovement() && GetCharacterMovement()->IsSwimming();
}

// ---------------------------------------------------------------------------------------------
// Grapple
// ---------------------------------------------------------------------------------------------

AActor* ASoulsKnight::FindGrappleTarget() const
{
	if (ASoulsKnight* Locked = LockTarget.Get())
	{
		return FVector::Dist(Locked->GetActorLocation(), GetActorLocation()) <= GrappleFoeRange ? Locked : nullptr;
	}
	const AController* C = GetController();
	if (!C)
	{
		return nullptr;
	}
	FVector ViewLoc;
	FRotator ViewRot;
	C->GetPlayerViewPoint(ViewLoc, ViewRot);
	const FVector ViewDir = ViewRot.Vector();
	const FVector Eye = GetActorLocation() + FVector(0.f, 0.f, 60.f);

	AActor* Best = nullptr;
	float BestScore = TNumericLimits<float>::Max();
	auto Consider = [&](AActor* Candidate, const FVector& Point, float Range)
	{
		const float FromMe = FVector::Dist(Point, GetActorLocation());
		if (FromMe > Range || FromMe < 250.f)
		{
			return;
		}
		const FVector To = Point - ViewLoc;
		const float Dot = FVector::DotProduct(ViewDir, To.GetSafeNormal());
		if (Dot < 0.9f)
		{
			return;
		}
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(GrappleSight), false, this);
		Params.AddIgnoredActor(Candidate);
		const FVector End = Point - (Point - Eye).GetSafeNormal() * 40.f;
		if (GetWorld()->LineTraceSingleByChannel(Hit, Eye, End, ECC_Visibility, Params))
		{
			return;
		}
		const float Score = (1.f - Dot) * 9000.f + FromMe * 0.25f;
		if (Score < BestScore)
		{
			BestScore = Score;
			Best = Candidate;
		}
	};
	for (TActorIterator<AGrapplePoint> It(GetWorld()); It; ++It)
	{
		Consider(*It, It->GetActorLocation(), GrappleRange);
	}
	for (TActorIterator<ASoulsKnight> It(GetWorld()); It; ++It)
	{
		if (*It != this && It->Team != Team && It->CanBeLockedOn())
		{
			Consider(*It, It->GetActorLocation() + FVector(0.f, 0.f, 40.f), GrappleFoeRange);
		}
	}
	return Best;
}

void ASoulsKnight::GrapplePressed()
{
	if (IsDead() || IsBusy() || IsSwimming() || GrappleMode != EGrappleMode::None || GetUpFirst())
	{
		return;
	}
	AActor* Target = FindGrappleTarget();
	if (!Target && IsPlayerControlled())
	{
		// No grapple point or foe in view: hook whatever ledge the camera is on.
		FVector Hook, Ground;
		if (FindLedge(Hook, Ground))
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			const FVector Out = (GetActorLocation() - Hook).GetSafeNormal2D();
			if (AGrapplePoint* Anchor = GetWorld()->SpawnActor<AGrapplePoint>(AGrapplePoint::StaticClass(), Hook, (-Out).Rotation(), Params))
			{
				Anchor->MakeLedgeAnchor(Ground);
				Target = Anchor;
			}
		}
	}
	if (!Target || !SpendStamina(GrappleCost))
	{
		return;
	}
	if (bGliding)
	{
		EndGlide();
	}
	ASoulsTorch::DropWielded(this);
	StartGrapple(Target);
}

void ASoulsKnight::StartGrapple(AActor* Target)
{
	SetBlocking(false);
	GrappleTarget = Target;
	if (Cast<AGrapplePoint>(Target))
	{
		GrappleMode = EGrappleMode::ToPoint;
		GrappleHook = Target->GetActorLocation();
	}
	else
	{
		const ASoulsKnight* Foe = Cast<ASoulsKnight>(Target);
		const ASoulsEnemy* Enemy = Cast<ASoulsEnemy>(Target);
		const bool bLarge = (Foe && Foe->GetActorScale3D().X > 1.2f) || (Enemy && Enemy->bIsBoss);
		GrappleMode = bLarge ? EGrappleMode::ToFoe : EGrappleMode::ReelFoe;
		GrappleHook = Target->GetActorLocation() + FVector(0.f, 0.f, 30.f);
	}
	FaceTowards(GrappleHook);
	PlayAction(EKnightAction::Grapple, nullptr, 1.f);
	GetWorldTimerManager().ClearTimer(ActionTimer); // the grapple ends itself
	GrappleT = 0.f;
	GrappleSpeed = 0.f;
	SetGrappleBeat(EGrappleBeat::Throw);
	PlayGrapplePose(GuardBreakMontage, 0.06f, GrappleThrowRate, AbilityThrowFrom);
	PlaySound(RollSound, 0.4f);
}

void ASoulsKnight::SetGrappleBeat(EGrappleBeat Beat)
{
	GrappleBeat = Beat;
	GrappleBeatTime = 0.f;
	GrappleLine->SetVisibility(Beat == EGrappleBeat::Cast || Beat == EGrappleBeat::Reel || Beat == EGrappleBeat::Haul || Beat == EGrappleBeat::Miss);
}

void ASoulsKnight::PlayGrapplePose(UAnimMontage* Montage, float BlendIn, float Rate, float StartFraction)
{
	UAnimInstance* Anim = GetMesh()->GetAnimInstance();
	GrapplePose = Montage;
	if (Anim && Montage)
	{
		Anim->Montage_PlayWithBlendIn(Montage, FAlphaBlendArgs(BlendIn), Rate, EMontagePlayReturnType::MontageLength, Montage->GetPlayLength() * StartFraction);
	}
}

void ASoulsKnight::HoldGrapplePose(float Fraction)
{
	UAnimInstance* Anim = GetMesh()->GetAnimInstance();
	const UAnimMontage* Montage = GrapplePose.Get();
	if (Anim && Montage && Anim->Montage_IsActive(Montage))
	{
		Anim->Montage_Pause(Montage);
		Anim->Montage_SetPosition(Montage, Montage->GetPlayLength() * Fraction);
	}
}

void ASoulsKnight::StopGrapplePose(float BlendOut)
{
	UAnimInstance* Anim = GetMesh()->GetAnimInstance();
	const UAnimMontage* Montage = GrapplePose.Get();
	if (Anim && Montage && Anim->Montage_IsActive(Montage))
	{
		Anim->Montage_Stop(BlendOut, Montage);
	}
	GrapplePose = nullptr;
}

void ASoulsKnight::ClearGrappleBeat(float BlendOut)
{
	if (GrappleBeat == EGrappleBeat::Miss || GrappleBeat == EGrappleBeat::Land)
	{
		SetGrappleBeat(EGrappleBeat::None);
		StopGrapplePose(BlendOut);
	}
}

void ASoulsKnight::TickGrapple(float DeltaSeconds)
{
	GrappleBeatTime += DeltaSeconds;
	if (IsSwimming())
	{
		bGrappleLandPending = false;
	}
	if (GrappleMode != EGrappleMode::None)
	{
		const AActor* Target = GrappleTarget.Get();
		ASoulsKnight* Foe = Cast<ASoulsKnight>(GrappleTarget.Get());
		const float Reach = (GrappleMode == EGrappleMode::ToPoint ? GrappleRange : GrappleFoeRange) * GrappleReachSlack;
		// Gone, dead, melted into shadow, or out of reach: the hook has nothing to hold.
		const bool bLost = !Target || (Foe && !Foe->CanBeLockedOn())
			|| FVector::Dist(Target->GetActorLocation(), GetActorLocation()) > Reach;
		if (bLost || GrappleBeatTime > AbilityBeatLimit)
		{
			if (GrappleBeat == EGrappleBeat::Reel || GrappleBeat == EGrappleBeat::Haul)
			{
				EndGrapple(false);
			}
			else
			{
				MissGrapple();
			}
		}
		else
		{
			if (Foe)
			{
				GrappleHook = Foe->GetActorLocation() + FVector(0.f, 0.f, 30.f);
				FaceTowards(GrappleHook);
			}
			switch (GrappleBeat)
			{
			case EGrappleBeat::Throw:
			{
				// The hook leaves the hand on the clip's release frame.
				const UAnimInstance* Anim = GetMesh()->GetAnimInstance();
				const UAnimMontage* Clip = GrapplePose.Get();
				const bool bReleased = Anim && Clip && Anim->Montage_IsActive(Clip)
					? Anim->Montage_GetPosition(Clip) >= Clip->GetPlayLength() * GrappleReleaseFraction
					: GrappleBeatTime >= AbilityThrowNoClip;
				if (bReleased)
				{
					ReleaseHook();
				}
				break;
			}
			case EGrappleBeat::Cast:
				TickHook(DeltaSeconds, Foe);
				break;
			case EGrappleBeat::Reel:
			{
				const float Taut = FMath::Clamp(GrappleBeatTime / FMath::Max(GrappleReelTime, 0.01f), 0.f, 1.f);
				HoldGrapplePose(AbilityHeaveTaut * Taut);
				if (Taut >= 1.f)
				{
					StartHaul(Foe);
				}
				break;
			}
			case EGrappleBeat::Haul:
				TickHaul(DeltaSeconds, Foe);
				break;
			default:
				EndGrapple(false);
				break;
			}
		}
	}
	else if (GrappleBeat == EGrappleBeat::Miss && GrappleLine->IsVisible())
	{
		// The empty hook comes back to the hand.
		const FVector Hand = GetMesh()->GetSocketLocation(AbilityOffHand);
		GrappleTip = FMath::VInterpConstantTo(GrappleTip, Hand, DeltaSeconds, GrappleHookSpeed);
		if (FVector::DistSquared(GrappleTip, Hand) < FMath::Square(30.f))
		{
			GrappleLine->SetVisibility(false);
		}
	}
	TickGrappleLanding();
	TickGrappleLean(DeltaSeconds);
}

void ASoulsKnight::ReleaseHook()
{
	GrappleTip = GetMesh()->GetSocketLocation(AbilityOffHand);
	SetGrappleBeat(EGrappleBeat::Cast);
	// The arm stays out after it, along the line.
	PlayGrapplePose(ThrowMontage, 0.08f, 1.f, AbilityCastPose);
	HoldGrapplePose(AbilityCastPose);
	PlayRandomSound(SwingSounds, 0.5f);
}

void ASoulsKnight::TickHook(float DeltaSeconds, ASoulsKnight* Foe)
{
	const FVector From = GrappleTip;
	GrappleTip = FMath::VInterpConstantTo(From, GrappleHook, DeltaSeconds, GrappleHookSpeed);
	if (Foe)
	{
		// Thrown at a locked foe behind a wall (nothing checked the view): it clatters off the wall.
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(GrappleHook), false, this);
		Params.AddIgnoredActor(Foe);
		if (GetWorld()->LineTraceSingleByChannel(Hit, From, GrappleTip, ECC_Visibility, Params) && !Cast<APawn>(Hit.GetActor()))
		{
			GrappleTip = Hit.ImpactPoint;
			MissGrapple();
			return;
		}
	}
	if (!GrappleTip.Equals(GrappleHook, 1.f))
	{
		return;
	}
	// Rolled clear of it.
	if (Foe && Foe->Action == EKnightAction::Roll && Foe->ActionElapsed >= Foe->RollInvulnerableStart && Foe->ActionElapsed <= Foe->RollInvulnerableEnd)
	{
		MissGrapple();
		return;
	}
	HookBites(Foe);
}

void ASoulsKnight::HookBites(ASoulsKnight* Foe)
{
	SetGrappleBeat(EGrappleBeat::Reel);
	PlayGrapplePose(GuardBreakMontage, 0.06f, 1.f, 0.f);
	HoldGrapplePose(0.f);
	PlayRandomSound(BlockSounds, 0.4f);
	if (GrappleMode == EGrappleMode::ReelFoe && Foe)
	{
		// The foe is yanked off its feet and can't act until it lands at your blade.
		Foe->Interrupt();
		Foe->PlayAction(EKnightAction::Staggered, Foe->HitMontage, 2.f);
	}
}

void ASoulsKnight::StartHaul(ASoulsKnight* Foe)
{
	ACharacter* Mover = GrappleMode == EGrappleMode::ReelFoe ? static_cast<ACharacter*>(Foe) : static_cast<ACharacter*>(this);
	GrappleStart = Mover->GetActorLocation();
	GrappleT = 0.f;
	GrappleSpeed = 0.f;
	if (const AGrapplePoint* Point = Cast<AGrapplePoint>(GrappleTarget.Get()))
	{
		GrappleEnd = Point->GetLandingLocation(GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	}
	UCharacterMovementComponent* Movement = Mover->GetCharacterMovement();
	Movement->SetMovementMode(MOVE_Falling);
	Movement->GravityScale = 0.f;
	SetGrappleBeat(EGrappleBeat::Haul);
	if (GrappleMode != EGrappleMode::ReelFoe)
	{
		// Off your feet, the off hand high on the line. (Reeling a foe in goes on with the heave.)
		PlayGrapplePose(HealMontage, 0.12f, 1.f, AbilityHaulArmUp);
		HoldGrapplePose(AbilityHaulArmUp);
	}
	PlayRandomSound(SwingSounds, 0.5f);
}

void ASoulsKnight::TickHaul(float DeltaSeconds, ASoulsKnight* Foe)
{
	ACharacter* Mover = GrappleMode == EGrappleMode::ReelFoe ? static_cast<ACharacter*>(Foe) : static_cast<ACharacter*>(this);

	// The far end can move: the foe you're flying at, or you, the one reeling.
	if (GrappleMode == EGrappleMode::ToFoe)
	{
		const FVector Back = (GetActorLocation() - Foe->GetActorLocation()).GetSafeNormal2D();
		GrappleEnd = Foe->GetActorLocation() + Back * (95.f * Foe->GetActorScale3D().X + 45.f) + FVector(0.f, 0.f, 40.f);
	}
	else if (GrappleMode == EGrappleMode::ReelFoe)
	{
		GrappleEnd = GetActorLocation() + GetActorForwardVector() * 150.f;
	}

	// The line winds up to speed, and how far along it the body is follows from that.
	const bool bLineIn = GrappleT >= 1.f;
	const float TopSpeed = GrappleHaulSpeed * (GrappleMode == EGrappleMode::ReelFoe ? AbilityReelFoeSpeed : 1.f);
	GrappleSpeed = FMath::Min(GrappleSpeed + GrappleHaulAcceleration * DeltaSeconds, FMath::Max(TopSpeed, 100.f));
	const float Length = FMath::Max(FVector::Dist(GrappleStart, GrappleEnd), 50.f);
	GrappleT = FMath::Min(GrappleT + GrappleSpeed * DeltaSeconds / Length, 1.f);
	const float T = GrappleT;
	// The arm draws in as the line shortens: a foe is heaved in, or the knight pulls up past its own hand.
	HoldGrapplePose(GrappleMode == EGrappleMode::ReelFoe
		? FMath::Lerp(AbilityHeaveTaut, AbilityHeaveFull, T)
		: FMath::Lerp(AbilityHaulArmUp, AbilityHaulArmDown, FMath::Clamp((T - 0.35f) / 0.65f, 0.f, 1.f)));
	const float Lift = GrappleMode == EGrappleMode::ToPoint ? FMath::Max(160.f, FVector::Dist(GrappleStart, GrappleEnd) * 0.22f) : 70.f;
	const FVector Control = (GrappleStart + GrappleEnd) * 0.5f + FVector(0.f, 0.f, Lift);
	const FVector Point = FMath::Lerp(FMath::Lerp(GrappleStart, Control, T), FMath::Lerp(Control, GrappleEnd, T), T);
	FVector Velocity = (Point - Mover->GetActorLocation()) / FMath::Max(DeltaSeconds, 0.001f);
	Velocity = Velocity.GetClampedToMaxSize(5000.f);
	Mover->GetCharacterMovement()->Velocity = Velocity;
	if (Mover == this && !Velocity.IsNearlyZero())
	{
		SetActorRotation(FRotator(0.f, (GrappleMode == EGrappleMode::ToPoint ? Velocity : GrappleHook - GetActorLocation()).Rotation().Yaw, 0.f));
	}

	const float Remaining = FVector::Dist(Mover->GetActorLocation(), GrappleEnd);
	// A frame after the line is all in, so the last stretch is flown rather than skipped.
	if (bLineIn || (GrappleMode != EGrappleMode::ToPoint && Remaining < 70.f))
	{
		// Something got in the way, or the foe moved: no leaping cut from out here.
		EndGrapple(GrappleMode == EGrappleMode::ToPoint || Remaining < AbilityFoeReach);
	}
}

void ASoulsKnight::MissGrapple()
{
	// Only before the hook bites, so nothing's movement has been touched.
	const bool bThrown = GrappleBeat == EGrappleBeat::Cast;
	GrappleMode = EGrappleMode::None;
	GrappleTarget = nullptr;
	SetGrappleBeat(EGrappleBeat::Miss);
	if (!bThrown)
	{
		GrappleLine->SetVisibility(false); // it never left the hand
	}
	// Haul the empty line back, off balance, and gather yourself: the shield-break clip, whole.
	const float Recovery = FMath::Max(GrappleMissTime, 0.05f);
	PlayGrapplePose(GuardBreakMontage, 0.1f, GuardBreakMontage ? GuardBreakMontage->GetPlayLength() / Recovery : 1.f, 0.f);
	ActionElapsed = 0.f;
	ActionDuration = Recovery;
	GetWorldTimerManager().SetTimer(ActionTimer, this, &ASoulsKnight::EndAction, Recovery, false);
	PlaySound(RollSound, 0.3f);
}

void ASoulsKnight::StartGrappleLanding(float FallSpeed)
{
	if (FallSpeed < GrappleSoftLandSpeed || !CrouchIdleMontage)
	{
		return; // light on its feet: the anim blueprint's own landing is enough
	}
	// The further the fall, the quicker and deeper the knees give and the longer they stay bent.
	const FVector2D Falls(GrappleSoftLandSpeed, FMath::Max(GrappleHardLandSpeed, GrappleSoftLandSpeed + 1.f));
	GrappleBeatLength = FMath::GetMappedRangeValueClamped(Falls, FVector2D(GrappleSoftLandTime, GrappleHardLandTime), FallSpeed);
	SetGrappleBeat(EGrappleBeat::Land);
	PlayGrapplePose(CrouchIdleMontage, FMath::GetMappedRangeValueClamped(Falls, FVector2D(0.18f, 0.07f), FallSpeed), 1.f, 0.f);
}

void ASoulsKnight::TickGrappleLanding()
{
	if (GrappleBeat != EGrappleBeat::Land)
	{
		return;
	}
	// The knight is free the whole time: anything it does ends this, and so does the stick after a moment.
	const UCharacterMovementComponent* Movement = GetCharacterMovement();
	const bool bActs = IsBusy() || bBlocking || Stance != EKnightStance::Standing || IsSwimming() || Movement->IsFalling()
		|| (ShadowMelt && ShadowMelt->IsMerged());
	const bool bWalksOff = !Movement->GetCurrentAcceleration().IsNearlyZero() && GrappleBeatTime >= GrappleLandMoveTime;
	if (bActs || bWalksOff || GrappleBeatTime >= GrappleBeatLength)
	{
		ClearGrappleBeat(bActs ? 0.1f : 0.22f);
	}
}

void ASoulsKnight::TickGrappleLean(float DeltaSeconds)
{
	if (WallRun && WallRun->IsWallRunning())
	{
		GrappleLean = 0.f; // the wall run tips the body itself
		return;
	}
	float Want = 0.f;
	if (GrappleBeat == EGrappleBeat::Haul && GrappleMode != EGrappleMode::ReelFoe)
	{
		// Hung back under a line that goes up, head down along one that goes down; harder the faster it pulls.
		const FVector Along = (GrappleHook - GetActorLocation()).GetSafeNormal();
		const float Climb = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(static_cast<float>(Along.Z), -1.f, 1.f)));
		Want = FMath::Clamp(Climb * 0.6f, -GrappleHaulLean, GrappleHaulLean) * FMath::Clamp(GrappleSpeed / FMath::Max(GrappleHaulSpeed, 1.f), 0.f, 1.f);
	}
	if (Want == 0.f && GrappleLean == 0.f)
	{
		return;
	}
	GrappleLean = FMath::FInterpTo(GrappleLean, Want, DeltaSeconds, 10.f);
	if (Want == 0.f && FMath::Abs(GrappleLean) < 0.2f)
	{
		GrappleLean = 0.f;
	}
	const FQuat Tilt = FRotator(GrappleLean, 0.f, 0.f).Quaternion(); // about the capsule's centre
	GetMesh()->SetRelativeLocationAndRotation(Tilt.RotateVector(GrappleMeshLocation), Tilt * GrappleMeshRotation);
}

void ASoulsKnight::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Gone in mid-pull (fell off the world, the level closing): don't leave a hooked foe weightless.
	ASoulsKnight* Foe = Cast<ASoulsKnight>(GrappleTarget.Get());
	if (GrappleMode == EGrappleMode::ReelFoe && GrappleBeat == EGrappleBeat::Haul && Foe)
	{
		Foe->GetCharacterMovement()->GravityScale = 1.f;
	}
	GrappleMode = EGrappleMode::None;
	GrappleTarget = nullptr;
	Super::EndPlay(EndPlayReason);
}

void ASoulsKnight::EndGrapple(bool bArrived)
{
	const EGrappleMode Mode = GrappleMode;
	const bool bHauling = GrappleBeat == EGrappleBeat::Haul;
	const bool bHooked = bHauling || GrappleBeat == EGrappleBeat::Reel;
	ASoulsKnight* Foe = Cast<ASoulsKnight>(GrappleTarget.Get());
	GrappleMode = EGrappleMode::None;
	GrappleTarget = nullptr;
	SetGrappleBeat(EGrappleBeat::None);
	StopGrapplePose(0.2f);

	if (bHauling)
	{
		ACharacter* Mover = (Mode == EGrappleMode::ReelFoe && Foe) ? static_cast<ACharacter*>(Foe) : static_cast<ACharacter*>(this);
		UCharacterMovementComponent* Movement = Mover->GetCharacterMovement();
		Movement->GravityScale = 1.f;
		if (Movement->MovementMode == MOVE_Falling)
		{
			Movement->Velocity = Movement->Velocity.GetClampedToMaxSize(250.f);
		}
		GetCharacterMovement()->GravityScale = 1.f;
		// However the flight ended, it comes down from here.
		bGrappleLandPending = Mode != EGrappleMode::ReelFoe;
	}

	if (Mode == EGrappleMode::ToFoe && bArrived && Foe && !Foe->IsDead())
	{
		// Reeled in on the big one: carry the momentum into a falling cut.
		FaceTowards(Foe->GetActorLocation());
		UAnimMontage* Leap = SwordComboMontages.Num() > 2 ? SwordComboMontages[2].Get() : HeavyAttackMontage.Get();
		PlayAction(EKnightAction::HeavyAttack, Leap, 0.8f, 0.35f);
		HitThisSwing.Reset();
		const TWeakObjectPtr<ASoulsKnight> WeakThis(this);
		const TWeakObjectPtr<ASoulsKnight> WeakFoe(Foe);
		GetWorldTimerManager().SetTimer(HitTimer, [WeakThis, WeakFoe]()
		{
			if (WeakThis.IsValid() && WeakFoe.IsValid() && !WeakFoe->IsDead())
			{
				const FVector Impact = WeakFoe->GetActorLocation() + FVector(0.f, 0.f, 60.f);
				WeakFoe->ReceiveMelee(WeakThis.Get(), WeakThis->HeavyDamage * 1.7f, 60.f, 80.f, true, Impact);
			}
		}, 0.22f, false);
		return;
	}
	if (Mode == EGrappleMode::ReelFoe && bHooked && Foe && !Foe->IsDead())
	{
		// Dragged to your feet, dazed: a free opening, and a critical if it never saw you coming.
		Foe->Shock(bArrived ? 1.4f : 0.8f);
	}
	EndAction();
	if (Mode == EGrappleMode::ToPoint && bArrived && IsPlayerControlled())
	{
		// Reeled up to the ledge: flung up and over it, tumbling - and free to glide (A) from the top.
		const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
		LaunchCharacter(Forward * AbilityLaunchForward + FVector(0.f, 0.f, AbilityLaunchUp), true, true);
		GrappleLaunchTime = GetWorld()->GetTimeSeconds();
		bGrappleLaunched = true;
		if (UAnimInstance* Anim = GetMesh()->GetAnimInstance(); Anim && RollMontage)
		{
			Anim->Montage_Play(RollMontage, 1.25f);
		}
		PlayRandomSound(SwingSounds, 0.6f);
		UE_LOG(LogUnrealSoulslike, Log, TEXT("Grapple: launched off the ledge at %s"), *GetActorLocation().ToCompactString());
	}
}

bool ASoulsKnight::FindLedge(FVector& OutHook, FVector& OutGround) const
{
	const AController* C = GetController();
	if (!C)
	{
		return false;
	}
	FVector ViewLoc;
	FRotator ViewRot;
	C->GetPlayerViewPoint(ViewLoc, ViewRot);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(GrappleLedge), true, this);
	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, ViewLoc, ViewLoc + ViewRot.Vector() * GrappleRange, ECC_Visibility, Params)
		|| Cast<APawn>(Hit.GetActor()))
	{
		return false;
	}
	const FVector Point = Hit.ImpactPoint;
	if (FVector::Dist(Point, GetActorLocation()) < 300.f)
	{
		return false;
	}
	if (Hit.ImpactNormal.Z > 0.7f)
	{
		// Looking at a top: land on it.
		OutGround = Point;
		OutHook = Point + FVector(0.f, 0.f, 20.f);
	}
	else
	{
		// Looking at a wall: find its top edge above the hit, and the walkable ground just behind it.
		const FVector Into = Point - FVector(Hit.ImpactNormal.X, Hit.ImpactNormal.Y, 0.f).GetSafeNormal() * 60.f;
		FHitResult Top;
		if (!GetWorld()->LineTraceSingleByChannel(Top, Into + FVector(0.f, 0.f, 1600.f), Into - FVector(0.f, 0.f, 60.f), ECC_Visibility, Params)
			|| Top.ImpactNormal.Z < 0.7f || Top.bStartPenetrating)
		{
			return false;
		}
		OutGround = Top.ImpactPoint;
		OutHook = FVector(Point.X, Point.Y, Top.ImpactPoint.Z);
	}
	// Somewhere worth going: not below the feet, and room to stand.
	if (OutGround.Z < GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 50.f)
	{
		return false;
	}
	const float Half = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	return !GetWorld()->OverlapBlockingTestByChannel(OutGround + FVector(0.f, 0.f, Half + 10.f), FQuat::Identity, ECC_Pawn,
		FCollisionShape::MakeCapsule(GetCapsuleComponent()->GetScaledCapsuleRadius() * 0.8f, Half), Params);
}

void ASoulsKnight::StartGlide()
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (bGliding || !bGrappleLaunched || IsDead() || IsSwimming() || !Movement->IsFalling() || GrappleMode != EGrappleMode::None)
	{
		return;
	}
	bGliding = true;
	Movement->GravityScale = 0.15f;
	Movement->bOrientRotationToMovement = false;
	// Spread out flat, face down, arms wide.
	if (UAnimInstance* Anim = GetMesh()->GetAnimInstance(); Anim && SwimMontage)
	{
		Anim->Montage_Play(SwimMontage, 1.f);
		Anim->Montage_Pause(SwimMontage);
	}
	UE_LOG(LogUnrealSoulslike, Log, TEXT("Grapple: gliding from %.0f cm up"), GetActorLocation().Z);
}

void ASoulsKnight::EndGlide()
{
	if (!bGliding)
	{
		return;
	}
	bGliding = false;
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->GravityScale = 1.f;
	Movement->bOrientRotationToMovement = true;
	if (UAnimInstance* Anim = GetMesh()->GetAnimInstance(); Anim && SwimMontage && Anim->Montage_IsActive(SwimMontage))
	{
		Anim->Montage_Stop(0.25f, SwimMontage);
	}
}

void ASoulsKnight::TickGlide(float DeltaSeconds)
{
	if (!bGliding)
	{
		return;
	}
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (IsDead() || IsSwimming() || !Movement->IsFalling())
	{
		EndGlide();
		bGrappleLaunched = false;
		return;
	}
	// Bank round toward the stick.
	const FVector Stick = Movement->GetCurrentAcceleration().GetSafeNormal2D();
	FRotator Facing(0.f, GetActorRotation().Yaw, 0.f);
	if (!Stick.IsNearlyZero())
	{
		Facing = FMath::RInterpConstantTo(Facing, FRotator(0.f, Stick.Rotation().Yaw, 0.f), DeltaSeconds, AbilityGlideTurn);
		SetActorRotation(Facing);
	}
	// Carried forward on the air, sinking slowly.
	FVector Velocity = Movement->Velocity;
	const FVector Want = Facing.Vector() * AbilityGlideSpeed;
	const FVector Flat = FMath::VInterpTo(FVector(Velocity.X, Velocity.Y, 0.f), Want, DeltaSeconds, 1.8f);
	Velocity.X = Flat.X;
	Velocity.Y = Flat.Y;
	// A glide never climbs: whatever the launch left it, it eases to a steady gentle sink.
	Velocity.Z = FMath::FInterpTo(Velocity.Z, -AbilityGlideSink, DeltaSeconds, 2.5f);
	Movement->Velocity = Velocity;
}

void ASoulsKnight::UpdateGrappleLine()
{
	if (!GrappleLine->IsVisible())
	{
		return;
	}
	const FVector Hand = GetMesh()->GetSocketLocation(AbilityOffHand);
	// In the air (out, or coming back empty) the hook is wherever it has got to; once it bites, it's on the target.
	const bool bBitten = GrappleBeat == EGrappleBeat::Reel || GrappleBeat == EGrappleBeat::Haul;
	const FVector Hook = bBitten ? GrappleHook : GrappleTip;
	const FVector Span = Hook - Hand;
	const float Length = Span.Size();
	if (Length < 1.f)
	{
		return;
	}
	GrappleLine->SetWorldLocationAndRotation((Hand + Hook) * 0.5f, FRotationMatrix::MakeFromZ(Span / Length).Rotator());
	GrappleLine->SetWorldScale3D(FVector(0.025f, 0.025f, Length / 100.f));
}

// ---------------------------------------------------------------------------------------------
// Pounce, brace, impale
// ---------------------------------------------------------------------------------------------

ASoulsKnight* ASoulsKnight::FindIncomingPouncer() const
{
	for (TActorIterator<ASoulsKnight> It(GetWorld()); It; ++It)
	{
		if (It->IsPouncing() && It->PounceTarget.Get() == this && FVector::Dist(It->GetActorLocation(), GetActorLocation()) < 1400.f)
		{
			return *It;
		}
	}
	return nullptr;
}

void ASoulsKnight::StartBrace()
{
	ASoulsTorch::DropWielded(this);
	SetBlocking(false);
	if (ASoulsKnight* Pouncer = FindIncomingPouncer())
	{
		FaceTowards(Pouncer->GetActorLocation());
	}
	// Set the blade like a pike: the heavy thrust, held at full extension.
	PlayAction(EKnightAction::Brace, HeavyAttackMontage, 1.1f, 0.45f);
	const TWeakObjectPtr<ASoulsKnight> WeakThis(this);
	GetWorldTimerManager().SetTimer(BlockHoldTimer, [WeakThis]()
	{
		if (WeakThis.IsValid() && WeakThis->IsBracing())
		{
			if (UAnimInstance* Anim = WeakThis->GetMesh()->GetAnimInstance())
			{
				Anim->Montage_Pause(WeakThis->HeavyAttackMontage);
			}
		}
	}, 0.12f, false);
	PlayRandomSound(SwingSounds, 0.5f);
}

void ASoulsKnight::BeginPounce(ASoulsKnight* Target)
{
	if (IsDead() || IsBusy() || !Target || GetCharacterMovement()->IsFalling())
	{
		return;
	}
	PounceTarget = Target;
	bPounceAirborne = false;
	FaceTowards(Target->GetActorLocation());
	// Crouch behind the shield, then spring.
	PlayAction(EKnightAction::Pounce, BlockMontage, AbilityPounceWindup + AbilityPounceFlight + 1.2f);
	GetWorldTimerManager().SetTimer(PounceTimer, this, &ASoulsKnight::LaunchPounce, AbilityPounceWindup, false);
}

void ASoulsKnight::LaunchPounce()
{
	ASoulsKnight* Target = PounceTarget.Get();
	if (Action != EKnightAction::Pounce || !Target || Target->IsDead())
	{
		EndAction();
		return;
	}
	// A ballistic arc that comes down on where the target is heading.
	const FVector Aim = Target->GetActorLocation() + Target->GetVelocity() * 0.25f + FVector(0.f, 0.f, 40.f);
	const FVector Delta = Aim - GetActorLocation();
	const float Gravity = FMath::Abs(GetWorld()->GetGravityZ()) * GetCharacterMovement()->GravityScale;
	const float Time = AbilityPounceFlight;
	FVector Launch = Delta / Time;
	Launch.Z = (Delta.Z + 0.5f * Gravity * Time * Time) / Time;
	FaceTowards(Aim);
	LaunchCharacter(Launch, true, true);
	PounceVelocity = Launch;
	bPounceAirborne = true;
	if (SwordComboMontages.Num() > 2 && SwordComboMontages[2])
	{
		if (UAnimInstance* Anim = GetMesh()->GetAnimInstance())
		{
			Anim->Montage_Play(SwordComboMontages[2], 1.1f, EMontagePlayReturnType::MontageLength, 0.2f);
		}
	}
	PlayRandomSound(SwingSounds, 1.f);
	ActionElapsed = 0.f;
}

void ASoulsKnight::TickPounce(float DeltaSeconds)
{
	if (!bPounceAirborne)
	{
		return;
	}
	if (Action != EKnightAction::Pounce)
	{
		bPounceAirborne = false;
		return;
	}
	// Hold the leap's carry: the movement component's air braking would otherwise drop it short.
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (Movement->IsFalling())
	{
		Movement->Velocity.X = PounceVelocity.X;
		Movement->Velocity.Y = PounceVelocity.Y;
	}
	ASoulsKnight* Target = PounceTarget.Get();
	if (Target && !Target->IsDead())
	{
		// Contact anywhere from beside to right on top of the target (pawns slide off each other).
		const float Flat = FVector::Dist2D(GetActorLocation(), Target->GetActorLocation());
		const float Rise = GetActorLocation().Z - Target->GetActorLocation().Z;
		if (Flat < 175.f && Rise > -40.f && Rise < 260.f)
		{
			bPounceAirborne = false;
			const bool bFacing = FVector::DotProduct(Target->GetActorForwardVector(), (GetActorLocation() - Target->GetActorLocation()).GetSafeNormal2D()) > 0.2f;
			if (Target->IsBracing() && bFacing)
			{
				Target->ImpalePouncer(this);
			}
			else
			{
				Target->GetPinned(this);
			}
			return;
		}
	}
	if (ActionElapsed > 0.2f && GetCharacterMovement()->IsMovingOnGround())
	{
		// Missed: a clumsy landing, wide open.
		bPounceAirborne = false;
		PlayAction(EKnightAction::Staggered, HitMontage, 0.9f);
	}
}

void ASoulsKnight::GetPinned(ASoulsKnight* Pouncer)
{
	if (IsDead())
	{
		return;
	}
	if (Action == EKnightAction::Roll && ActionElapsed >= RollInvulnerableStart && ActionElapsed <= RollInvulnerableEnd)
	{
		return;
	}
	const FVector Away = (GetActorLocation() - Pouncer->GetActorLocation()).GetSafeNormal2D();
	PlayRandomSound(HitSounds, 1.f);
	PlayRandomSound(HurtSounds, 0.9f);
	ReceivedDamage(Pouncer->PounceDamage, GetActorLocation() + FVector(0.f, 0.f, 60.f), Away);
	if (bBlocking && FVector::DotProduct(GetActorForwardVector(), -Away) > 0.2f)
	{
		// A raised shield takes the brunt, but the weight still knocks you back.
		Stamina -= 45.f;
		LoseHealth(Pouncer->PounceDamage * 0.35f, Pouncer);
	}
	else
	{
		LoseHealth(Pouncer->PounceDamage, Pouncer);
	}
	if (!IsDead())
	{
		Interrupt();
		PlayAction(EKnightAction::Staggered, StaggerMontage ? StaggerMontage.Get() : HitMontage.Get(), 1.2f);
		GetCharacterMovement()->AddImpulse(Away * 500.f, true);
	}
	Hitstop(0.12f);
	KickCamera(1.f);
	Pouncer->GetCharacterMovement()->Velocity = -Away * 300.f + FVector(0.f, 0.f, 150.f);
}

void ASoulsKnight::ImpalePouncer(ASoulsKnight* Pouncer)
{
	if (!Pouncer || Pouncer->IsDead())
	{
		return;
	}
	PlaySound(CriticalSound, 1.f);
	PlayRandomSound(HitSounds, 1.f);
	Hitstop(0.24f);
	KickCamera(1.f);
	PlayAction(EKnightAction::Critical, nullptr, 1.3f);

	// Run through on the braced blade, held aloft for a beat.
	Pouncer->Impaler = this;
	Pouncer->Interrupt();
	Pouncer->GetCharacterMovement()->StopMovementImmediately();
	Pouncer->GetCharacterMovement()->DisableMovement();
	Pouncer->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
	Pouncer->SetActorLocationAndRotation(GetActorLocation() + Forward * 115.f + FVector(0.f, 0.f, 115.f),
		FRotator(-62.f, (-Forward).Rotation().Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	Pouncer->PlayAction(EKnightAction::Impaled, Pouncer->StaggerMontage, 1.f);
	Pouncer->ReceivedDamage(Pouncer->CurrentHP, Pouncer->GetActorLocation(), -Forward);
	Pouncer->Hitstop(0.24f);
	Pouncer->bKilledByAmbush = true;

	const TWeakObjectPtr<ASoulsKnight> WeakThis(this);
	const TWeakObjectPtr<ASoulsKnight> WeakPouncer(Pouncer);
	FTimerHandle RollOff;
	GetWorldTimerManager().SetTimer(RollOff, [WeakThis, WeakPouncer]()
	{
		if (!WeakThis.IsValid() || !WeakPouncer.IsValid() || WeakPouncer->IsDead())
		{
			return;
		}
		ASoulsKnight* Victim = WeakPouncer.Get();
		Victim->SetActorRotation(FRotator(0.f, Victim->GetActorRotation().Yaw, 0.f));
		Victim->LoseHealth(Victim->CurrentHP + 1.f, WeakThis.Get());
		// ...and it slides off the blade to one side.
		const FVector Side = WeakThis->GetActorRightVector() * (FMath::RandBool() ? 1.f : -1.f);
		Victim->GetMesh()->AddImpulse((Side * 420.f + WeakThis->GetActorForwardVector() * 120.f + FVector(0.f, 0.f, 80.f)), NAME_None, true);
		WeakThis->PlayRandomSound(WeakThis->HitSounds, 0.6f);
	}, 0.8f, false);
}

// ---------------------------------------------------------------------------------------------
// Fear and shock
// ---------------------------------------------------------------------------------------------

void ASoulsKnight::AddFear(float Amount)
{
	Fear = FMath::Clamp(Fear + Amount, 0.f, 100.f);
	LastFearTime = GetWorld()->GetTimeSeconds();
}

void ASoulsKnight::Shock(float Duration)
{
	if (IsDead() || Action == EKnightAction::Crippled || Action == EKnightAction::Impaled)
	{
		return;
	}
	Interrupt();
	GetWorldTimerManager().ClearTimer(ActionTimer);
	PlayAction(EKnightAction::Shocked, GuardBreakMontage ? GuardBreakMontage.Get() : HitMontage.Get(), Duration);
	LastAmbushTime = GetWorld()->GetTimeSeconds();
	AddFear(20.f);
}

void ASoulsKnight::TickFear(float DeltaSeconds)
{
	if (Fear > 0.f && GetWorld()->GetTimeSeconds() - LastFearTime > 4.f)
	{
		Fear = FMath::Max(0.f, Fear - 7.f * DeltaSeconds);
	}
}

// ---------------------------------------------------------------------------------------------
// Swimming
// ---------------------------------------------------------------------------------------------

void ASoulsKnight::TickSwimming(float DeltaSeconds)
{
	const bool bSwim = IsSwimming();
	UAnimInstance* Anim = GetMesh()->GetAnimInstance();
	if (bSwim)
	{
		if (!bWasSwimming)
		{
			Interrupt();
			GetWorldTimerManager().ClearTimer(ActionTimer);
			Action = EKnightAction::None;
			LockTarget = nullptr;
			PlayRandomSound(FootstepSounds, 0.6f);
		}
		// Float at the surface, head and shoulders out (no diving).
		UCharacterMovementComponent* Movement = GetCharacterMovement();
		if (const APhysicsVolume* Water = Movement->GetPhysicsVolume())
		{
			const float Surface = Water->GetComponentsBoundingBox().Max.Z;
			const float TargetZ = Surface - 45.f;
			const float Lift = FMath::Clamp((TargetZ - GetActorLocation().Z) * 4.f, -150.f, 300.f);
			Movement->Velocity.Z = FMath::FInterpTo(Movement->Velocity.Z, Lift, DeltaSeconds, 6.f);
		}
		const bool bMoving = GetVelocity().Size2D() > 60.f;
		UAnimMontage* Want = bMoving ? SwimMontage.Get() : SwimIdleMontage.Get();
		UAnimMontage* Other = bMoving ? SwimIdleMontage.Get() : SwimMontage.Get();
		if (Anim && Want && !Anim->Montage_IsPlaying(Want))
		{
			if (Other)
			{
				Anim->Montage_Stop(0.3f, Other);
			}
			Anim->Montage_Play(Want, 1.f);
			const FName Section = Want->GetSectionName(0);
			Anim->Montage_SetNextSection(Section, Section, Want);
		}
	}
	else if (bWasSwimming && Anim)
	{
		if (SwimMontage)
		{
			Anim->Montage_Stop(0.25f, SwimMontage);
		}
		if (SwimIdleMontage)
		{
			Anim->Montage_Stop(0.25f, SwimIdleMontage);
		}
	}
	bWasSwimming = bSwim;
}

// ---------------------------------------------------------------------------------------------
// Stealth stances: crouch, dive prone, army crawl
// ---------------------------------------------------------------------------------------------

namespace
{
	// Keep a looping stance montage going (and the one it replaces stopped).
	void AbilityLoopMontage(UAnimInstance* Anim, UAnimMontage* Want, UAnimMontage* Other, float Rate)
	{
		if (!Anim || !Want || Anim->Montage_IsPlaying(Want))
		{
			return;
		}
		if (Other && Anim->Montage_IsActive(Other))
		{
			Anim->Montage_Stop(0.25f, Other);
		}
		Anim->Montage_Play(Want, Rate);
		const FName Section = Want->GetSectionName(0);
		Anim->Montage_SetNextSection(Section, Section, Want);
	}

	// Lie still, face down: the crawl held mid-stroke.
	void AbilityHoldLying(UAnimInstance* Anim, UAnimMontage* Crawl)
	{
		if (!Anim || !Crawl)
		{
			return;
		}
		if (!Anim->Montage_IsActive(Crawl))
		{
			Anim->Montage_Play(Crawl, 1.f);
		}
		Anim->Montage_Pause(Crawl);
	}
}

float ASoulsKnight::GetVisibilityScale() const
{
	switch (Stance)
	{
	case EKnightStance::Prone: return 0.3f;
	case EKnightStance::Crouched: return 0.55f;
	default: return bSprinting ? 1.15f : 1.f;
	}
}

float ASoulsKnight::GetNoiseRadius() const
{
	// Inside this radius an enemy notices you whichever way it faces. Walking (not jogging) keeps it
	// inside backstab reach; crouching or crawling all but silences you.
	const float Speed = GetVelocity().Size2D();
	switch (Stance)
	{
	case EKnightStance::Prone: return 50.f;
	case EKnightStance::Crouched: return 110.f;
	default:
		if (bSprinting)
		{
			return 950.f;
		}
		return Speed > 350.f ? 420.f : (Speed > 60.f ? 190.f : 140.f);
	}
}

void ASoulsKnight::SetStance(EKnightStance NewStance)
{
	if (NewStance == Stance)
	{
		return;
	}
	Stance = NewStance;
	if (NewStance != EKnightStance::Standing)
	{
		bSprintToggled = false;
		SetBlocking(false);
	}
	if (UAnimInstance* Anim = GetMesh()->GetAnimInstance())
	{
		for (UAnimMontage* Montage : { CrouchIdleMontage.Get(), CrouchMoveMontage.Get(), CrawlMontage.Get(), GetUpMontage.Get() })
		{
			if (Montage && Anim->Montage_IsActive(Montage))
			{
				Anim->Montage_Stop(0.25f, Montage);
			}
		}
	}
}

bool ASoulsKnight::GetUpFirst()
{
	if (Stance != EKnightStance::Prone || IsDead())
	{
		return false;
	}
	if (!IsBusy())
	{
		GetUpFromProne();
	}
	return true;
}

void ASoulsKnight::DiveProne()
{
	if (Stance == EKnightStance::Prone || IsDead() || IsBusy() || IsSwimming())
	{
		return;
	}
	const FVector Stick = GetCharacterMovement()->GetCurrentAcceleration().GetSafeNormal2D();
	const bool bMoving = !Stick.IsNearlyZero() || GetVelocity().Size2D() > 200.f;
	const FVector Forward = Stick.IsNearlyZero() ? GetActorForwardVector().GetSafeNormal2D() : Stick;
	PlayAction(EKnightAction::StanceShift, nullptr, bMoving ? 0.6f : 0.45f);
	SetStance(EKnightStance::Prone);
	SetActorRotation(FRotator(0.f, Forward.Rotation().Yaw, 0.f));
	// A running leap flat onto the belly; from a standstill just drop.
	LaunchCharacter(Forward * (bMoving ? 560.f : 120.f) + FVector(0.f, 0.f, bMoving ? 190.f : 0.f), true, true);
	AbilityHoldLying(GetMesh()->GetAnimInstance(), CrawlMontage);
	PlayRandomSound(FootstepSounds, 0.5f);
	UE_LOG(LogTemp, Log, TEXT("Stealth: %s dives prone"), *GetName());
}

void ASoulsKnight::GetUpFromProne()
{
	if (Stance != EKnightStance::Prone)
	{
		return;
	}
	Stance = EKnightStance::Standing;
	if (UAnimInstance* Anim = GetMesh()->GetAnimInstance())
	{
		if (CrawlMontage && Anim->Montage_IsActive(CrawlMontage))
		{
			Anim->Montage_Stop(0.2f, CrawlMontage);
		}
	}
	// Push up off the belly through a crouch (the get-up clip starts on its back, so it would flip).
	PlayAction(EKnightAction::StanceShift, CrouchIdleMontage, 0.5f);
	UE_LOG(LogTemp, Log, TEXT("Stealth: %s gets up"), *GetName());
}

void ASoulsKnight::TickStance(float DeltaSeconds)
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (Stance != EKnightStance::Standing
		&& (IsDead() || IsSwimming() || (Movement->IsFalling() && Action != EKnightAction::StanceShift)))
	{
		SetStance(EKnightStance::Standing);
	}
	float WantDrop = 0.f;
	UAnimInstance* Anim = GetMesh()->GetAnimInstance();
	if (Anim && !IsBusy() && Stance != EKnightStance::Standing)
	{
		const bool bMoving = GetVelocity().Size2D() > 30.f;
		if (Stance == EKnightStance::Crouched)
		{
			AbilityLoopMontage(Anim, bMoving ? CrouchMoveMontage.Get() : CrouchIdleMontage.Get(),
				bMoving ? CrouchIdleMontage.Get() : CrouchMoveMontage.Get(), 1.f);
		}
		else if (bMoving)
		{
			if (CrawlMontage && Anim->Montage_IsActive(CrawlMontage) && !Anim->Montage_IsPlaying(CrawlMontage))
			{
				Anim->Montage_Resume(CrawlMontage);
				Anim->Montage_SetPlayRate(CrawlMontage, 0.75f);
				const FName Section = CrawlMontage->GetSectionName(0);
				Anim->Montage_SetNextSection(Section, Section, CrawlMontage);
			}
			AbilityLoopMontage(Anim, CrawlMontage, nullptr, 0.75f);
		}
		else
		{
			AbilityHoldLying(Anim, CrawlMontage);
		}
	}
	if (Stance == EKnightStance::Prone)
	{
		WantDrop = CrawlMeshDrop;
	}
	if (WantDrop > 0.f || MeshDrop > 0.01f)
	{
		MeshDrop = FMath::FInterpTo(MeshDrop, WantDrop, DeltaSeconds, 8.f);
		FVector Relative = GetMesh()->GetRelativeLocation();
		Relative.Z = BaseMeshZ - MeshDrop;
		GetMesh()->SetRelativeLocation(Relative);
	}
}

// ---------------------------------------------------------------------------------------------
// Idle talk
// ---------------------------------------------------------------------------------------------

void ASoulsKnight::SetTalking(bool bNewTalking)
{
	UAnimInstance* Anim = GetMesh()->GetAnimInstance();
	if (bNewTalking)
	{
		bTalking = true;
		if (Anim && TalkMontage && !Anim->IsAnyMontagePlaying())
		{
			Anim->Montage_Play(TalkMontage, FMath::FRandRange(0.9f, 1.1f));
			const FName Section = TalkMontage->GetSectionName(0);
			Anim->Montage_SetNextSection(Section, Section, TalkMontage);
		}
	}
	else if (bTalking)
	{
		bTalking = false;
		if (Anim && TalkMontage)
		{
			Anim->Montage_Stop(0.35f, TalkMontage);
		}
	}
}

void ASoulsKnight::PlayGesture()
{
	UAnimInstance* Anim = GetMesh()->GetAnimInstance();
	if (Anim && !GestureMontages.IsEmpty() && !IsBusy())
	{
		if (UAnimMontage* Gesture = GestureMontages[FMath::RandRange(0, GestureMontages.Num() - 1)])
		{
			Anim->Montage_Play(Gesture, 1.f);
		}
	}
}
