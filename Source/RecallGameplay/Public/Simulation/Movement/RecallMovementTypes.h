// Copyright (C) 2024 Van de Walle Bastien
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
// http://www.apache.org/licenses/LICENSE-2.0

#pragma once

#include "CoreMinimal.h"
#include "Collection/VariableCollectionTypes.h"
#include "NativeGameplayTags.h"

#include "RecallMovementTypes.generated.h"

RECALLGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_IgnoreMovement);
RECALLGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Grounded);

RECALLGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Attribute_MovementSpeedModifier);

UENUM(meta=(BitFlags, UseEnumValuesAsMaskValuesInEditor="true"))
enum class ERecallMovementRotationAxis : uint8
{
	None		= 0				UMETA(Hidden),
	
	X			= 1 << 0,
	Y			= 1 << 1,

	All			= X | Y
};
ENUM_CLASS_FLAGS(ERecallMovementRotationAxis)

constexpr bool EnumHasAnyFlags(uint8 Flags, ERecallMovementRotationAxis Contains) { return (Flags & static_cast<uint8>(Contains)) != 0; }

USTRUCT()
struct RECALLGAMEPLAY_API FRecallMovementSettings
{
	GENERATED_BODY()

	/** If true, movement input is ignored while the entity is not supported by the ground. */
	UPROPERTY(EditAnywhere)
	bool bOnlyMoveOnGround = true;
	
	/** World axes of the facing direction used to rotate the entity while it moves. No axis selected disables the rotation. */
	UPROPERTY(EditAnywhere, meta=(Bitmask, BitmaskEnum="/Script/RecallGameplay.ERecallMovementRotationAxis"))
	uint8 RotateAxis = static_cast<uint8>(ERecallMovementRotationAxis::All);
	
	/** Interpolation speed towards the facing direction. Higher is faster, 0 rotates instantly. */
	UPROPERTY(EditAnywhere, meta=(EditCondition="RotateAxis != 0", ClampMin=0.0f))
	float RotateInterpSpeed = 10.0f;
	
	/** If true, the entity faces its control rotation while moving. Otherwise, or without a controller, it faces its movement direction. */
	UPROPERTY(EditAnywhere, meta=(EditCondition="RotateAxis != 0"))
	bool bFaceControlRotation = true;

	/** Vertical velocity set on the entity when it jumps. */
	UPROPERTY(EditAnywhere, meta=(ClampMin="0", UIMin="0", Units="CentimetersPerSecond"), DisplayName="Jump Z Velocity")
	float JumpZVelocityCentimetersPerSecond = 420.0f;

protected:
	/** Speed (cm/s) gained each simulation frame until the target velocity is reached. 0 reaches it instantly. Not used by crowd movement. */
	UPROPERTY(EditAnywhere, meta=(Units="CentimetersPerSecondSquared", ClampMin=0.0f))
	float Acceleration = 100.0f;

	/** Speed (cm/s) lost each simulation frame when there is no movement input. 0 stops instantly. Not used by crowd movement. */
	UPROPERTY(EditAnywhere, meta=(Units="CentimetersPerSecondSquared", ClampMin=0.0f))
	float Deceleration = 300.0f;

	/** Maximum movement speed, before the Attribute.MovementSpeedModifier attribute is applied. Can be bound to a variable collection. */
	UPROPERTY(EditAnywhere, DisplayName="Speed", meta=(Units="CentimetersPerSecond", ClampMin=0.0f))
	FVariableCollectionFloat MovementSpeed = 1000.0f;

	/** Migrated into MovementSpeed on load. 0 means "not loaded from old data". */
	UPROPERTY(meta=(DeprecatedProperty))
	float Speed_DEPRECATED = 0.0f;

public:
	/**
	 * Migrates the deprecated speed into MovementSpeed (editor only). Called by the owning trait on load.
	 * @return True if any data was changed, so the owner can mark itself dirty.
	 */
	bool Reload();

	float GetAcceleration() const;
	float GetDeceleration() const;
	float GetSpeed() const;
	float GetSpeedCentimetersPerSecond() const;
};
