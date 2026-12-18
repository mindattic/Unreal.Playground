#pragma once

#include "CoreMinimal.h"

// One-shot sounds synthesised in code (like the knight's whistle), for the moves that had no sound asset: the jump,
// the landing and the lock-on. They play through the default sound class, so the engine's volume applies to them.
enum class ESoulsSynth : uint8
{
	Jump,
	Land,
	LockOn,
	LockOff,
	Count
};

namespace SoulsSynth
{
	void Play(const UObject* WorldContext, ESoulsSynth Sound, const FVector& Where, float Volume = 1.f);
}
