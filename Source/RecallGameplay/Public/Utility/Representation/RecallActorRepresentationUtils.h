// Copyright (C) 2024 Van de Walle Bastien
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
// http://www.apache.org/licenses/LICENSE-2.0

#pragma once

#include "CoreMinimal.h"
#include "StructUtils/StructView.h"

class AActor;
class URecallPhysicsSubsystem;
class USkeletalMeshComponent;
struct FJPRPhysicsCharacterFragment;
struct FMassEntityQuery;
struct FMassExecutionContext;
struct FRecallControllerFragment;
struct FRecallMovementFragment;
struct FRecallPhysicsBodyFragment;

/** Optional fragments used to update the animation of an actor. */
struct FRecallActorAnimationContext
{
	const FRecallMovementFragment* Movement = nullptr;
	const FRecallPhysicsBodyFragment* Body = nullptr;
	const FJPRPhysicsCharacterFragment* Character = nullptr;
	const FRecallControllerFragment* Controller = nullptr;
};

namespace Recall::Representation::Utils
{
	/** Adds the optional requirements needed by GetActorDesc. */
	RECALLGAMEPLAY_API void AddActorDescRequirements(FMassEntityQuery& EntityQuery);

	/**
	 * Description used to create the actors of the current chunk, invalid if there is none.
	 * References the shared fragment of the chunk, so it must not be stored.
	 */
	RECALLGAMEPLAY_API FConstStructView GetActorDesc(const FMassExecutionContext& Context);

	RECALLGAMEPLAY_API USkeletalMeshComponent* GetSkeletalMeshComponent(const AActor* Actor);

	/** Updates the anim instance and the external tick of the actor's skeletal mesh, if any. */
	RECALLGAMEPLAY_API void UpdateActorAnimation(const AActor* Actor, const FRecallActorAnimationContext& AnimationContext,
		const URecallPhysicsSubsystem& PhysicsSystem, float DeltaTime, float DeltaFrame);
}
