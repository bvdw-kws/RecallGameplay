// Copyright (C) 2024 Van de Walle Bastien
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
// http://www.apache.org/licenses/LICENSE-2.0


#include "Utility/Representation/RecallActorRepresentationUtils.h"

#include "Actor/RecallSkeletalMeshActorRepresentationInterface.h"
#include "Animation/RecallAnimInstance.h"
#include "Animation/SkeletalMeshActor.h"
#include "Components/SkeletalMeshComponent.h"
#include "MassEntityQuery.h"
#include "MassExecutionContext.h"
#include "Physics/RecallPhysicsObjects.h"
#include "Simulation/Controller/RecallControllerFragments.h"
#include "Simulation/Movement/RecallMovementFragments.h"
#include "Simulation/Physics/RecallPhysicsBodyFragment.h"
#include "Simulation/Physics/RecallPhysicsCharacterFragments.h"
#include "Simulation/Representation/RecallActorRepresentationFragments.h"
#include "System/Physics/RecallPhysicsSubsystem.h"
#include "Utility/Math/RecallMathUtils.h"

namespace Recall::Representation::Utils
{
	void AddActorDescRequirements(FMassEntityQuery& EntityQuery)
	{
		EntityQuery.AddConstSharedRequirement<FRecallSkeletalMeshActorRepresentationConstSharedFragment>(EMassFragmentPresence::Optional);
		EntityQuery.AddConstSharedRequirement<FRecallStaticMeshActorRepresentationConstSharedFragment>(EMassFragmentPresence::Optional);
		EntityQuery.AddConstSharedRequirement<FRecallActorRepresentationConstSharedFragment>(EMassFragmentPresence::Optional);
		EntityQuery.AddConstSharedRequirement<FRecallDecalActorRepresentationConstSharedFragment>(EMassFragmentPresence::Optional);
	}

	FConstStructView GetActorDesc(const FMassExecutionContext& Context)
	{
		if (const auto* SkeletalMeshSharedFragment = Context.GetConstSharedFragmentPtr<FRecallSkeletalMeshActorRepresentationConstSharedFragment>())
		{
			return FConstStructView::Make(SkeletalMeshSharedFragment->Definition);
		}

		if (const auto* StaticMeshSharedFragment = Context.GetConstSharedFragmentPtr<FRecallStaticMeshActorRepresentationConstSharedFragment>())
		{
			return FConstStructView::Make(StaticMeshSharedFragment->Definition);
		}

		if (const auto* ActorSharedFragment = Context.GetConstSharedFragmentPtr<FRecallActorRepresentationConstSharedFragment>())
		{
			return FConstStructView::Make(ActorSharedFragment->Definition);
		}

		if (const auto* DecalSharedFragment = Context.GetConstSharedFragmentPtr<FRecallDecalActorRepresentationConstSharedFragment>())
		{
			return FConstStructView::Make(DecalSharedFragment->Desc);
		}

		return FConstStructView();
	}

	USkeletalMeshComponent* GetSkeletalMeshComponent(const AActor* Actor)
	{
		if (const ASkeletalMeshActor* SkeletalMeshActor = Cast<ASkeletalMeshActor>(Actor))
		{
			return SkeletalMeshActor->GetSkeletalMeshComponent();
		}

		if (IsValid(Actor) && Actor->Implements<URecallSkeletalMeshActorRepresentationInterface>())
		{
			return IRecallSkeletalMeshActorRepresentationInterface::Execute_GetSkeletalMeshComponent(Actor);
		}

		return nullptr;
	}

	void UpdateActorAnimation(const AActor* Actor, const FRecallActorAnimationContext& AnimationContext,
		const URecallPhysicsSubsystem& PhysicsSystem, const float DeltaTime, const float DeltaFrame)
	{
		USkeletalMeshComponent* Component = GetSkeletalMeshComponent(Actor);
		if (Component == nullptr)
		{
			return;
		}

		URecallAnimInstance* AnimInstance = Cast<URecallAnimInstance>(Component->GetAnimInstance());
		if (IsValid(AnimInstance))
		{
			if (AnimationContext.Movement)
			{
				AnimInstance->MovementDirection = FVector2f(
					AnimationContext.Movement->MovementDirection.X, AnimationContext.Movement->MovementDirection.Y);
			}

			if (AnimationContext.Body)
			{
				const FConstRecallPhysicsBodyView Body = PhysicsSystem.GetBody(AnimationContext.Body->BodyHandle);
				if (Body.IsValid())
				{
					AnimInstance->PhysicsVelocity = Recall::Math::Utils::UnitsPerFrameToPerSecond(
						Body.GetLinearVelocity());
				}
			}

			if (AnimationContext.Character)
			{
				AnimInstance->bGrounded = AnimationContext.Character->bIsSupported;
			}

			if (AnimationContext.Controller)
			{
				AnimInstance->ControlRotation = AnimationContext.Controller->ControlRotation;
			}
		}

		const float AnimationDeltaTime = DeltaTime * DeltaFrame;

		// We don't want to actually set the delta time for the animation tick to 0 since it will cause a bug with anim notify states
		// triggering their Begin event multiple times.
		Component->SetExternalDeltaTime(AnimationDeltaTime > 0 ? AnimationDeltaTime : DeltaTime);

		const bool StopAnimationTick = DeltaFrame <= 0; // || AnimationFragment.bPauseAnimation
		Component->EnableExternalUpdate(!StopAnimationTick);
	}
}
