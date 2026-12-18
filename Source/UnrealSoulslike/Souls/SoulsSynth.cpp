#include "SoulsSynth.h"

#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"

namespace
{
	constexpr int32 KRate = 22050;

	// A sine sweeping From to To Hz, with filtered noise mixed in, a fast attack and an exponential decay.
	void Sweep(TArray<float>& Out, float From, float To, float Seconds, float Level, float Noise, float Decay)
	{
		const int32 Count = FMath::RoundToInt32(Seconds * KRate);
		if (Out.Num() < Count)
		{
			Out.SetNumZeroed(Count);
		}
		FRandomStream Random(11);
		double Phase = 0.0;
		float Low = 0.f;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const float U = static_cast<float>(Index) / Count;
			Phase += 2.0 * PI * FMath::Lerp(From, To, U) / KRate;
			Low += 0.3f * (Random.FRandRange(-1.f, 1.f) - Low);
			const float Env = FMath::Min(Index / (0.004f * KRate), 1.f) * FMath::Exp(-Decay * U) * (1.f - U);
			Out[Index] += Level * Env * (static_cast<float>(FMath::Sin(Phase)) * (1.f - Noise) + Low * Noise * 2.f);
		}
	}

	const TArray<int16>& Samples(ESoulsSynth Sound)
	{
		static TArray<int16> Cache[static_cast<int32>(ESoulsSynth::Count)];
		TArray<int16>& Pcm = Cache[static_cast<int32>(Sound)];
		if (Pcm.Num() > 0)
		{
			return Pcm;
		}
		TArray<float> Wave;
		switch (Sound)
		{
		case ESoulsSynth::Jump:
			Sweep(Wave, 180.f, 420.f, 0.22f, 0.5f, 0.75f, 3.f);
			break;
		case ESoulsSynth::Land:
			Sweep(Wave, 120.f, 45.f, 0.2f, 0.8f, 0.45f, 5.f);
			break;
		case ESoulsSynth::LockOn:
			Sweep(Wave, 1500.f, 1900.f, 0.07f, 0.35f, 0.f, 4.f);
			break;
		case ESoulsSynth::LockOff:
			Sweep(Wave, 1300.f, 900.f, 0.07f, 0.3f, 0.f, 4.f);
			break;
		default:
			break;
		}
		Pcm.SetNumUninitialized(Wave.Num());
		for (int32 Index = 0; Index < Wave.Num(); ++Index)
		{
			Pcm[Index] = static_cast<int16>(FMath::Clamp(Wave[Index], -1.f, 1.f) * 30000.f);
		}
		return Pcm;
	}
}

namespace SoulsSynth
{
	void Play(const UObject* WorldContext, ESoulsSynth Sound, const FVector& Where, float Volume)
	{
		const TArray<int16>& Pcm = Samples(Sound);
		if (!WorldContext || Pcm.Num() == 0 || Volume <= 0.f)
		{
			return;
		}
		USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>(GetTransientPackage());
		Wave->SetSampleRate(KRate);
		Wave->NumChannels = 1;
		Wave->Duration = static_cast<float>(Pcm.Num()) / KRate;
		Wave->SoundGroup = SOUNDGROUP_Default;
		Wave->bLooping = false;
		Wave->QueueAudio(reinterpret_cast<const uint8*>(Pcm.GetData()), Pcm.Num() * sizeof(int16));
		// A procedural wave plays silence once its samples run out, so the voice is stopped by hand.
		if (UAudioComponent* Voice = UGameplayStatics::SpawnSoundAtLocation(WorldContext, Wave, Where, FRotator::ZeroRotator, Volume))
		{
			Voice->StopDelayed(Wave->Duration + 0.05f);
		}
	}
}
