#include "SoulsGameMode.h"
#include "SoulsEnemy.h"
#include "SoulsShadowBoss.h"
#include "SoulsMonster.h" // [Bestiary UNR-T64]
#include "SoulsHUD.h"
#include "SoulsKnight.h"
#include "SiteOfGrace.h"
#include "GrapplePoint.h"
#include "SoulsPickup.h"
#include "CombatEnemy.h"
#include "CombatEnemySpawner.h"
#include "CombatPlayerController.h"
#include "Components/AudioComponent.h"
#include "Engine/TargetPoint.h"
#include "Components/ShadowMergeComponent.h"
#include "EndingWidget.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "MindAtticCapture.h"
#include "MindAtticHeadless.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "PauseMenuWidget.h"
#include "SoulslikeData.h"
#include "TimerManager.h"
#include "TitleScreenCamera.h"
#include "TitleScreenWidget.h"
#include "UnrealClient.h"
#include "PlaygroundShots.h"
#include "UnrealSoulslike.h"

ASoulsGameMode::ASoulsGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	HUDClass = ASoulsHUD::StaticClass();
	EnemyClass = ASoulsEnemy::StaticClass();
	BossClass = ASoulsBoss::StaticClass();
	ShadowBossClass = ASoulsShadowBoss::StaticClass();
	GraceClass = ASiteOfGrace::StaticClass();
	TitleScreenWidgetClass = UTitleScreenWidget::StaticClass();
	TitleScreenCameraClass = ATitleScreenCamera::StaticClass();
	PauseMenuWidgetClass = UPauseMenuWidget::StaticClass();
	EndingWidgetClass = UEndingWidget::StaticClass();
}

void ASoulsGameMode::BeginPlay()
{
	Super::BeginPlay();

	if (!ShouldSkipTitleScreen())
	{
		ShowTitleScreen();
		return;
	}

	StartIsland();
}

// True in a --headless run, or when the command line has a switch ending in "Demo"/"Shots": every
// automated/scripted run boots straight into the island, unchanged (UNR-T142/T186).
bool ASoulsGameMode::ShouldSkipTitleScreen()
{
	if (FMindAtticHeadless::IsActive())
	{
		return true;
	}
	TArray<FString> Tokens;
	FString(FCommandLine::Get()).ParseIntoArrayWS(Tokens);
	for (FString Token : Tokens)
	{
		if (!Token.StartsWith(TEXT("-")))
		{
			continue;
		}
		while (Token.StartsWith(TEXT("-")))
		{
			Token.RightChopInline(1);
		}
		int32 EqualsIndex;
		if (Token.FindChar('=', EqualsIndex))
		{
			Token.LeftInline(EqualsIndex);
		}
		if (Token.EndsWith(TEXT("Demo"), ESearchCase::IgnoreCase) || Token.EndsWith(TEXT("Shots"), ESearchCase::IgnoreCase))
		{
			return true;
		}
	}
	return IsTourRun();
}

bool ASoulsGameMode::IsTourRun()
{
	// -tour or --tour: FParse::Param turns down the second spelling, so the switches are read token by token.
	static const bool bTour = []()
	{
		TArray<FString> Tokens;
		FString(FCommandLine::Get()).ParseIntoArrayWS(Tokens);
		for (FString Token : Tokens)
		{
			if (!Token.StartsWith(TEXT("-")))
			{
				continue;
			}
			while (Token.StartsWith(TEXT("-")))
			{
				Token.RightChopInline(1);
			}
			if (Token.Equals(TEXT("tour"), ESearchCase::IgnoreCase))
			{
				return true;
			}
		}
		return false;
	}();
	return bTour;
}

void ASoulsGameMode::ShowTitleScreen()
{
	bTitleScreenActive = true;
	if (TitleScreenCameraClass)
	{
		TitleScreenCameraInstance = GetWorld()->SpawnActor<ATitleScreenCamera>(TitleScreenCameraClass);
	}
	if (TitleScreenWidgetClass)
	{
		TitleScreenWidgetInstance = CreateWidget<UTitleScreenWidget>(GetWorld(), TitleScreenWidgetClass);
		if (TitleScreenWidgetInstance)
		{
			TitleScreenWidgetInstance->AddToViewport();
		}
	}
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (TitleScreenCameraInstance)
		{
			PC->SetViewTarget(TitleScreenCameraInstance);
		}
		FInputModeUIOnly InputMode;
		if (TitleScreenWidgetInstance)
		{
			InputMode.SetWidgetToFocus(TitleScreenWidgetInstance->TakeWidget());
		}
		PC->SetInputMode(InputMode);
		PC->bShowMouseCursor = true;
	}
}

void ASoulsGameMode::StartNewGame()
{
	if (TitleScreenWidgetInstance)
	{
		TitleScreenWidgetInstance->RemoveFromParent();
		TitleScreenWidgetInstance = nullptr;
	}
	if (TitleScreenCameraInstance)
	{
		TitleScreenCameraInstance->Destroy();
		TitleScreenCameraInstance = nullptr;
	}
	bTitleScreenActive = false;

	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->bShowMouseCursor = false;
		if (!PC->GetPawn())
		{
			RestartPlayer(PC);
		}
	}

	StartIsland();
}

bool ASoulsGameMode::CanOpenPauseMenu() const
{
	// Not over the title screen, an open menu or the ending, and not in a filming run, where Esc quits
	// (ASoulsKnight::TickTour).
	if (bTitleScreenActive || PauseMenuInstance || bEndingPlaying || IsTourRun())
	{
		return false;
	}
	// A dead player is watching YOU DIED; for a moment after it there is no pawn at all. In a mech or the star
	// fighter the pawn isn't a knight, and the game still pauses.
	const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	const ASoulsKnight* Knight = Cast<ASoulsKnight>(Pawn);
	return Pawn && !(Knight && Knight->IsDead());
}

void ASoulsGameMode::OpenPauseMenu()
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PauseMenuWidgetClass || !CanOpenPauseMenu())
	{
		return;
	}
	PauseMenuInstance = CreateWidget<UPauseMenuWidget>(GetWorld(), PauseMenuWidgetClass);
	if (!PauseMenuInstance)
	{
		return;
	}
	if (!PC->SetPause(true))
	{
		PauseMenuInstance = nullptr;
		return;
	}
	// Whatever was held is let go, so nothing is still pressed when play resumes.
	if (ASoulsKnight* Knight = GetPlayerKnight())
	{
		Knight->BlockReleased();
	}
	PC->FlushPressedKeys();

	PauseMenuInstance->SetRestEnabled(CanRestAtLastGrace());
	PauseMenuInstance->AddToViewport(100);
	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(PauseMenuInstance->TakeWidget());
	PC->SetInputMode(InputMode);
	PC->bShowMouseCursor = true;
}

void ASoulsGameMode::ClosePauseMenu()
{
	if (!PauseMenuInstance)
	{
		return;
	}
	PauseMenuInstance->RemoveFromParent();
	PauseMenuInstance = nullptr;
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->bShowMouseCursor = false;
		PC->SetPause(false);
	}
}

bool ASoulsGameMode::CanRestAtLastGrace() const
{
	// As at the grace itself: not mid-action, not in a boss fight. And from firm ground only, so the knight
	// isn't pulled out of a swim, a climb, a glide or a shadow half way through.
	const ASoulsKnight* Knight = GetPlayerKnight();
	return LastGrace.IsValid() && !bBossFightActive && Knight && !Knight->IsDead() && !Knight->IsBusy()
		&& Knight->GetCharacterMovement()->IsMovingOnGround()
		&& !(Knight->ShadowMelt && Knight->ShadowMelt->IsMerged());
}

void ASoulsGameMode::RestAtLastGrace()
{
	ClosePauseMenu();
	if (!CanRestAtLastGrace())
	{
		return;
	}
	ASoulsKnight* Knight = GetPlayerKnight();
	ASiteOfGrace* Grace = LastGrace.Get();
	const FTransform Spot = Grace->GetRespawnTransform();
	Knight->GetCharacterMovement()->StopMovementImmediately();
	Knight->SetActorLocationAndRotation(Spot.GetLocation(), Spot.GetRotation(), false, nullptr, ETeleportType::TeleportPhysics);
	if (AController* Controller = Knight->GetController())
	{
		Controller->SetControlRotation(FRotator(0.f, Spot.Rotator().Yaw, 0.f));
	}
	Grace->Rest(Knight);
}

void ASoulsGameMode::QuitToTitle()
{
	ClosePauseMenu();
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		PC->RestartLevel();
	}
}

bool ASoulsGameMode::AreBothBossesFelled() const
{
	// Counts what is felled, not the order. A map with only one of the two (the test arena) has no ending.
	bool bWarden = false;
	bool bShade = false;
	for (const FSoulsSpawn& Spawn : Spawns)
	{
		if (!Spawn.bBoss)
		{
			continue;
		}
		if (!Spawn.bDefeated)
		{
			return false;
		}
		bWarden |= Spawn.Class == BossClass;
		bShade |= Spawn.Class == ShadowBossClass;
	}
	return bWarden && bShade;
}

void ASoulsGameMode::StartEnding()
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || bEndingPlaying)
	{
		return;
	}
	ClosePauseMenu();
	bEndingPlaying = true;
	EndingInstance = EndingWidgetClass ? CreateWidget<UEndingWidget>(GetWorld(), EndingWidgetClass) : nullptr;
	if (!EndingInstance)
	{
		QuitToTitle();
		return;
	}
	// The island stands still from here, so nothing can move, hurt or be hurt, and all input goes to the credits.
	// Pause, input mode, music and HUD all start afresh when QuitToTitle reloads the level.
	if (ASoulsKnight* Knight = GetPlayerKnight())
	{
		Knight->BlockReleased();
	}
	PC->FlushPressedKeys();
	PC->SetPause(true);
	ShowBanner(NSLOCTEXT("Souls", "IsleAtPeace", "THE ISLE IS AT PEACE"), FLinearColor(0.95f, 0.82f, 0.5f), ClosingBannerSeconds);
	if (GraceSound)
	{
		UGameplayStatics::PlaySound2D(this, GraceSound, 0.9f);
	}
	EndingInstance->SetBannerSeconds(ClosingBannerSeconds);
	EndingInstance->AddToViewport(200);
	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(EndingInstance->TakeWidget());
	PC->SetInputMode(InputMode);
	PC->bShowMouseCursor = false;
}

void ASoulsGameMode::StartIsland()
{
	// Epic's arena ships its own brawlers; the island's knights replace them.
	for (TActorIterator<ACombatEnemySpawner> It(GetWorld()); It; ++It)
	{
		It->Destroy();
	}
	for (TActorIterator<ACombatEnemy> It(GetWorld()); It; ++It)
	{
		It->Destroy();
	}

	GatherSpawns();
	RespawnEnemies(true);

	if (AmbientLoop)
	{
		AmbientComponent = UGameplayStatics::SpawnSound2D(this, AmbientLoop, 0.45f, 1.f, 0.f, nullptr, true, false);
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("IslandTour")))
	{
		RunVerificationTour();
	}
}

AActor* ASoulsGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	const FVector BeachWorld = FHebridesTerrain::Get().ToWorld(FHebridesTerrain::Get().LandingBeach);
	APlayerStart* Nearest = nullptr;
	float NearestDistSq = TNumericLimits<float>::Max();
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		const float DistSq = FVector::DistSquared(It->GetActorLocation(), BeachWorld);
		if (DistSq < NearestDistSq)
		{
			NearestDistSq = DistSq;
			Nearest = *It;
		}
	}
	return Nearest ? static_cast<AActor*>(Nearest) : Super::ChoosePlayerStart_Implementation(Player);
}

bool ASoulsGameMode::PlayerCanRestart_Implementation(APlayerController* Player)
{
	// The title screen gates the player's first possession until "New Game" is clicked
	// (StartNewGame calls RestartPlayer directly once it's dismissed).
	if (bTitleScreenActive)
	{
		return false;
	}
	return Super::PlayerCanRestart_Implementation(Player);
}

void ASoulsGameMode::GatherSpawns()
{
	Spawns.Reset();
	TArray<FTransform> GracePoints;
	for (TActorIterator<ATargetPoint> It(GetWorld()); It; ++It)
	{
		const FTransform Point = It->GetActorTransform();
		if (It->ActorHasTag(TEXT("Enemy")) || It->ActorHasTag(TEXT("Leaper")))
		{
			FSoulsSpawn& Spawn = Spawns.AddDefaulted_GetRef();
			Spawn.Class = EnemyClass;
			Spawn.Transform = Point;
			// Every third island knight (or any marked Leaper) springs from range.
			Spawn.bLeaper = It->ActorHasTag(TEXT("Leaper")) || (Spawns.Num() % 3 == 0);
			// [Bestiary UNR-T64] A "Bestiary_<Type>" tag posts that monster here instead (SoulsMonster.cpp).
			if (TSubclassOf<ASoulsEnemy> Monster = ASoulsMonster::ClassForMarker(*It))
			{
				Spawn.Class = Monster;
				Spawn.bLeaper = false;
			}
		}
		else if (It->ActorHasTag(TEXT("Loot")))
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			ASoulsPickup* Pickup = GetWorld()->SpawnActorDeferred<ASoulsPickup>(ASoulsPickup::StaticClass(), FTransform(Point.GetLocation() + FVector(0.f, 0.f, 30.f)));
			if (Pickup)
			{
				Pickup->Kind = It->ActorHasTag(TEXT("Seed")) ? ESoulsPickupKind::GoldenSeed
					: It->ActorHasTag(TEXT("Tear")) ? ESoulsPickupKind::CrimsonTear : ESoulsPickupKind::RuneCache;
				Pickup->FinishSpawning(FTransform(Point.GetLocation() + FVector(0.f, 0.f, 30.f)));
			}
		}
		else if (It->ActorHasTag(TEXT("Grapple")))
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			GetWorld()->SpawnActor<AGrapplePoint>(AGrapplePoint::StaticClass(), Point.GetLocation(), FRotator(0.f, Point.Rotator().Yaw, 0.f), Params);
		}
		else if (It->ActorHasTag(TEXT("Boss")))
		{
			AddBossSpawn(BossClass, Point, BossArenaRadius, BossMusic, 1.f);
		}
		else if (It->ActorHasTag(TEXT("ShadowBoss")))
		{
			AddBossSpawn(ShadowBossClass, Point, ShadowBossArenaRadius, ShadowBossMusic ? ShadowBossMusic.Get() : BossMusic.Get(), ShadowBossMusic ? 1.f : 0.84f);
		}
		else if (It->ActorHasTag(TEXT("Grace")))
		{
			GracePoints.Add(Point);
		}
	}

	// No markers (Epic's test arena): a small gauntlet around the player start, so it still plays.
	if (Spawns.IsEmpty())
	{
		FTransform Start = FTransform::Identity;
		for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
		{
			Start = It->GetActorTransform();
			break;
		}
		const FVector Origin = Start.GetLocation();
		const FVector Fwd = Start.GetRotation().GetForwardVector().GetSafeNormal2D();
		const FVector Right = FVector::CrossProduct(FVector::UpVector, Fwd);
		auto Add = [&](const FVector& Offset, bool bBoss)
		{
			FSoulsSpawn& Spawn = Spawns.AddDefaulted_GetRef();
			Spawn.Class = bBoss ? BossClass : EnemyClass;
			const FVector Location = Origin + Fwd * Offset.X + Right * Offset.Y + FVector(0.f, 0.f, bBoss ? 60.f : 0.f);
			Spawn.Transform = FTransform((-Fwd).Rotation(), Location);
			Spawn.bBoss = bBoss;
		};
		// Something to find, off to the side.
		if (ASoulsPickup* Seed = GetWorld()->SpawnActorDeferred<ASoulsPickup>(ASoulsPickup::StaticClass(), FTransform(Origin + Right * 400.f - Fwd * 200.f - FVector(0.f, 0.f, 60.f))))
		{
			Seed->Kind = ESoulsPickupKind::GoldenSeed;
			Seed->FinishSpawning(FTransform(Origin + Right * 400.f - Fwd * 200.f - FVector(0.f, 0.f, 60.f)));
		}
		// A hook point above the start, to try the grapple on.
		FActorSpawnParameters HookParams;
		HookParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		GetWorld()->SpawnActor<AGrapplePoint>(AGrapplePoint::StaticClass(), Origin - Fwd * 300.f + Right * 900.f + FVector(0.f, 0.f, 450.f),
			(-Right).Rotation(), HookParams);
		if (FParse::Param(FCommandLine::Get(), TEXT("ShadowBossTest")))
		{
			// The Shade alone, 12 m ahead of the start, facing the player.
			AddBossSpawn(ShadowBossClass, FTransform((-Fwd).Rotation(), Origin + Fwd * 1200.f), 1900.f,
				ShadowBossMusic ? ShadowBossMusic.Get() : BossMusic.Get(), ShadowBossMusic ? 1.f : 0.84f);
		}
		else
		{
			Add(FVector(900.f, -250.f, 0.f), false);
			Add(FVector(1150.f, 300.f, 0.f), false);
			Add(FVector(1250.f, -700.f, 0.f), false);
			Spawns.Last().bLeaper = true;
			if (!FParse::Param(FCommandLine::Get(), TEXT("NoBoss")))
			{
				AddBossSpawn(BossClass, FTransform((-Fwd).Rotation(), Origin + Fwd * 1700.f + FVector(0.f, 0.f, 60.f)), 1000.f, BossMusic, 1.f);
			}
		}
		GracePoints.Add(FTransform(Start.GetRotation(), Origin + Fwd * 250.f + Right * 250.f - FVector(0.f, 0.f, 90.f)));
	}

	for (const FTransform& Point : GracePoints)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		GetWorld()->SpawnActor<ASiteOfGrace>(GraceClass, Point.GetLocation() + FVector(0.f, 0.f, 90.f), Point.Rotator(), Params);
	}
}

FSoulsSpawn& ASoulsGameMode::AddBossSpawn(TSubclassOf<ASoulsEnemy> Class, const FTransform& Point, float ArenaRadius, USoundBase* Music, float MusicPitch)
{
	FSoulsSpawn& Spawn = Spawns.AddDefaulted_GetRef();
	Spawn.Class = Class;
	Spawn.Transform = Point;
	Spawn.bBoss = true;
	Spawn.ArenaCenter = Point.GetLocation();
	Spawn.ArenaRadius = ArenaRadius;
	Spawn.Music = Music;
	Spawn.MusicPitch = MusicPitch;
	return Spawn;
}

ASoulsEnemy* ASoulsGameMode::SpawnFrom(FSoulsSpawn& Spawn)
{
	if (!Spawn.Class)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	// Clear the ground at the class's own scale (the Warden 1.45x, the Shade 1.34x tall).
	const float HalfHeight = 90.f * Spawn.Class->GetDefaultObject<ASoulsEnemy>()->GetActorScale3D().Z;
	const FVector Location = Spawn.Transform.GetLocation() + FVector(0.f, 0.f, HalfHeight + 5.f);
	ASoulsEnemy* Enemy = GetWorld()->SpawnActor<ASoulsEnemy>(Spawn.Class, Location, FRotator(0.f, Spawn.Transform.Rotator().Yaw, 0.f), Params);
	Spawn.Actor = Enemy;
	if (Enemy && Spawn.bLeaper)
	{
		Enemy->MakeLeaper();
	}
	UE_LOG(LogUnrealSoulslike, Log, TEXT("Spawned %s at %s"), Enemy ? *Enemy->GetName() : TEXT("nothing"), *Location.ToString());
	return Enemy;
}

void ASoulsGameMode::RespawnEnemies(bool bIncludeBoss)
{
	// Every foe returns to its post at full health; a felled boss stays felled.
	for (FSoulsSpawn& Spawn : Spawns)
	{
		if (Spawn.bBoss && (Spawn.bDefeated || !bIncludeBoss))
		{
			continue;
		}
		if (ASoulsEnemy* Existing = Spawn.Actor.Get())
		{
			Existing->Destroy();
		}
		SpawnFrom(Spawn);
	}
}

ASoulsKnight* ASoulsGameMode::GetPlayerKnight() const
{
	return Cast<ASoulsKnight>(UGameplayStatics::GetPlayerPawn(this, 0));
}

ASoulsEnemy* ASoulsGameMode::GetActiveBoss() const
{
	if (!bBossFightActive || !Spawns.IsValidIndex(ActiveBossSpawn))
	{
		return nullptr;
	}
	return Spawns[ActiveBossSpawn].Actor.Get();
}

void ASoulsGameMode::ShowToast(const FText& Text)
{
	ToastText = Text;
	ToastTime = GetWorld()->GetTimeSeconds();
}

bool ASoulsGameMode::RequestAttackToken(ASoulsEnemy* Enemy)
{
	if (!Enemy || Enemy->bIsBoss)
	{
		return true;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	ASoulsEnemy* Holder = TokenHolder.Get();
	if (Holder && Holder != Enemy && !Holder->IsDead() && (Holder->IsAttacking() || Now - TokenTime < 1.1f))
	{
		return false;
	}
	TokenHolder = Enemy;
	TokenTime = Now;
	return true;
}

void ASoulsGameMode::ShowBanner(const FText& Text, const FLinearColor& Color, float Duration)
{
	BannerText = Text;
	BannerColor = Color;
	BannerTime = GetBannerClock();
	BannerDuration = Duration;
}

float ASoulsGameMode::GetBannerClock() const
{
	return bEndingPlaying ? GetWorld()->GetRealTimeSeconds() : GetWorld()->GetTimeSeconds();
}

void ASoulsGameMode::KnightDied(ASoulsKnight* Knight)
{
	if (!Knight)
	{
		return;
	}
	UE_LOG(LogUnrealSoulslike, Log, TEXT("Knight died: %s (team %d) at %s"), *Knight->GetName(), Knight->Team, *Knight->GetActorLocation().ToString());
	if (Knight->Team == 0)
	{
		if (bIslandWon)
		{
			return; // fell off the world before the ending began: back at grace, and it still plays
		}
		MindAttic::Media::Capture::Raise(TEXT("player-died"), MindAttic::Media::Capture::Data()
			.Str(TEXT("knight"), Knight->GetName())
			.Bool(TEXT("bossFight"), bBossFightActive));
		// YOU DIED: the runes are lost and the island resets once the player is back at grace.
		ShowBanner(NSLOCTEXT("Souls", "YouDied", "YOU DIED"), FLinearColor(0.62f, 0.03f, 0.02f), 4.6f);
		if (DiedSound)
		{
			UGameplayStatics::PlaySound2D(this, DiedSound, 1.f);
		}
		Runes = 0;
		if (bBossFightActive)
		{
			EndBossFight(false);
		}
		GetWorldTimerManager().SetTimer(ResetTimer, [this]() { RespawnEnemies(true); }, 5.2f, false);
		return;
	}

	// Surprise is rewarded: ambush kills pay half again, and the horror of it spreads.
	const bool bAmbush = Knight->WasKilledByAmbush();
	const int32 Reward = bAmbush ? Knight->RuneReward * 3 / 2 : Knight->RuneReward;
	LastRunesGained = Reward;
	LastRunesTime = GetWorld()->GetTimeSeconds();
	Runes += Reward;
	if (bAmbush)
	{
		LastAmbushKillTime = LastRunesTime;
	}
	const float Radius = bAmbush ? 2000.f : 1100.f;
	for (TActorIterator<ASoulsEnemy> It(GetWorld()); It; ++It)
	{
		if (*It == Knight || It->IsDead() || It->bFearless)
		{
			continue;
		}
		const float Distance = FVector::Dist(It->GetActorLocation(), Knight->GetActorLocation());
		if (Distance < Radius)
		{
			const float Falloff = 1.f - 0.6f * Distance / Radius;
			It->AddFear((bAmbush ? 62.f : 18.f) * Falloff);
		}
	}
	const ASoulsEnemy* Enemy = Cast<ASoulsEnemy>(Knight);
	if (Enemy && Enemy->bIsBoss)
	{
		MindAttic::Media::Capture::Raise(TEXT("boss-defeated"), MindAttic::Media::Capture::Data()
			.Str(TEXT("boss"), Enemy->GetName())
			.Bool(TEXT("ambush"), bAmbush));
		for (FSoulsSpawn& Spawn : Spawns)
		{
			if (Spawn.bBoss && Spawn.Actor.Get() == Enemy)
			{
				Spawn.bDefeated = true;
			}
		}
		if (GetActiveBoss() == Enemy)
		{
			EndBossFight(true);
		}
		ShowBanner(NSLOCTEXT("Souls", "GreatEnemyFelled", "GREAT ENEMY FELLED"), FLinearColor(0.95f, 0.78f, 0.38f), 6.f);
		if (FelledSound)
		{
			UGameplayStatics::PlaySound2D(this, FelledSound, 1.f);
		}
		// The last blow wins even if the player died just before it. Runs that skip the title screen (-tour, demos,
		// shots, headless) have none to return to, and co-op gets its own ending (UNR-T182).
		if (!bIslandWon && AreBothBossesFelled() && !ShouldSkipTitleScreen() && GetNetMode() == NM_Standalone)
		{
			bIslandWon = true;
			GetWorldTimerManager().SetTimer(EndingTimer, this, &ASoulsGameMode::StartEnding, EndingDelay, false);
		}
	}
}

void ASoulsGameMode::GraceDiscovered(ASiteOfGrace* Grace)
{
	LastGrace = Grace;
	ShowBanner(NSLOCTEXT("Souls", "GraceDiscovered", "LOST GRACE DISCOVERED"), FLinearColor(0.95f, 0.82f, 0.5f), 3.5f);
	if (GraceSound)
	{
		UGameplayStatics::PlaySound2D(this, GraceSound, 0.9f);
	}
}

void ASoulsGameMode::RestAtGrace(ASiteOfGrace* Grace, ASoulsKnight* Knight)
{
	if (bBossFightActive)
	{
		ShowBanner(NSLOCTEXT("Souls", "NoRest", "Cannot rest while foes are near"), FLinearColor(0.8f, 0.78f, 0.72f), 2.f);
		return;
	}
	LastGrace = Grace;
	Knight->RestoreAll();
	if (ACombatPlayerController* PC = Cast<ACombatPlayerController>(Knight->GetController()))
	{
		PC->SetRespawnTransform(Grace->GetRespawnTransform());
	}
	if (GraceSound)
	{
		UGameplayStatics::PlaySound2D(this, GraceSound, 0.7f);
	}
	ShowBanner(NSLOCTEXT("Souls", "Rested", "SITE OF GRACE"), FLinearColor(0.95f, 0.82f, 0.5f), 2.5f);
	RespawnEnemies(true);
}

void ASoulsGameMode::StartBossFight(int32 SpawnIndex)
{
	bBossFightActive = true;
	ActiveBossSpawn = SpawnIndex;
	const FSoulsSpawn& Spawn = Spawns[SpawnIndex];
	if (Spawn.Music)
	{
		MusicComponent = UGameplayStatics::SpawnSound2D(this, Spawn.Music, 0.65f, Spawn.MusicPitch, 0.f, nullptr, true, false);
	}
	if (AmbientComponent)
	{
		AmbientComponent->FadeOut(2.f, 0.f);
	}
	if (BossRoar)
	{
		UGameplayStatics::PlaySound2D(this, BossRoar, 0.9f);
	}
}

void ASoulsGameMode::EndBossFight(bool bWon)
{
	bBossFightActive = false;
	ActiveBossSpawn = INDEX_NONE;
	if (MusicComponent)
	{
		MusicComponent->FadeOut(bWon ? 4.f : 1.5f, 0.f);
		MusicComponent = nullptr;
	}
	if (AmbientComponent)
	{
		AmbientComponent->FadeIn(3.f, 0.45f);
	}
}

void ASoulsGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// Opens only: the game mode doesn't tick while paused, and the menu closes itself on the same keys.
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (PC->WasInputKeyJustPressed(EKeys::Escape) || PC->WasInputKeyJustPressed(EKeys::Gamepad_Special_Right))
		{
			OpenPauseMenu();
			return;
		}
	}
	const ASoulsKnight* Player = GetPlayerKnight();
	if (bBossFightActive)
	{
		// No fog walls: run far enough from the arena and the fight is abandoned; the boss returns
		// to its post at full health.
		if (Player && !Player->IsDead() && Spawns.IsValidIndex(ActiveBossSpawn))
		{
			FSoulsSpawn& Active = Spawns[ActiveBossSpawn];
			if (FVector::Dist2D(Player->GetActorLocation(), Active.ArenaCenter) > Active.ArenaRadius * 1.8f)
			{
				const int32 Abandoned = ActiveBossSpawn;
				EndBossFight(false);
				if (ASoulsEnemy* Boss = Spawns[Abandoned].Actor.Get())
				{
					Boss->Destroy();
				}
				SpawnFrom(Spawns[Abandoned]);
			}
		}
		return;
	}
	if (!Player || Player->IsDead())
	{
		return;
	}
	for (int32 i = 0; i < Spawns.Num(); ++i)
	{
		const FSoulsSpawn& Spawn = Spawns[i];
		if (Spawn.bBoss && !Spawn.bDefeated && Spawn.Actor.IsValid() && !Spawn.Actor->IsDead()
			&& FVector::Dist2D(Player->GetActorLocation(), Spawn.ArenaCenter) < Spawn.ArenaRadius)
		{
			StartBossFight(i);
			break;
		}
	}
}

// -IslandTour: screenshots of the map from the player start, each Site of Grace and the boss.
void ASoulsGameMode::RunVerificationTour()
{
	struct FStop { float Time; FString Name; };
	TArray<FTransform> Views;
	for (TActorIterator<ASiteOfGrace> It(GetWorld()); It; ++It)
	{
		Views.Add(It->GetActorTransform());
	}
	for (const FSoulsSpawn& Spawn : Spawns)
	{
		if (Spawn.bBoss)
		{
			Views.Add(Spawn.Transform);
		}
	}
	float Time = 3.f;
	int32 Index = 0;
	for (const FTransform& View : Views)
	{
		FTimerHandle Move;
		const FTransform Target = View;
		GetWorldTimerManager().SetTimer(Move, [this, Target]()
		{
			if (ASoulsKnight* Player = GetPlayerKnight())
			{
				const FVector Back = Target.GetRotation().GetForwardVector() * 400.f;
				Player->SetActorLocation(Target.GetLocation() + Back + FVector(0.f, 0.f, 120.f), false, nullptr, ETeleportType::TeleportPhysics);
				if (AController* C = Player->GetController())
				{
					C->SetControlRotation(FRotator(-12.f, (-Back).Rotation().Yaw, 0.f));
				}
			}
		}, Time, false);
		FTimerHandle Shot;
		const FString Name = FString::Printf(TEXT("Tour_%02d"), Index++);
		GetWorldTimerManager().SetTimer(Shot, [Name]() { PlaygroundShots::Take(Name, true); }, Time + 2.5f, false);
		Time += 4.f;
	}
}
