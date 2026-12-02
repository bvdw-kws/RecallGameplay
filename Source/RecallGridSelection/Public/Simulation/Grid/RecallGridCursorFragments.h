// Copyright (C) 2024 Van de Walle Bastien
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
// http://www.apache.org/licenses/LICENSE-2.0

#pragma once

#include "Mass/EntityElementTypes.h"
#include "Mass/EntityHandle.h"

#include "RecallGridCursorFragments.generated.h"

USTRUCT()
struct RECALLGRIDSELECTION_API FRecallGridSelectionFragment : public FMassFragment
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere)
	int32 GridCellIndex = INDEX_NONE;
};

/**
 * On the cursor entity: follows the cursor of its owner, an entity with FRecallGridCursorOwnerFragment.
 * Updated by the simulation so the cursor is an entity like any other one (e.g. it is mirrored across the grid edges).
 */
USTRUCT()
struct RECALLGRIDSELECTION_API FRecallGridCursorFragment : public FMassFragment
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere)
	FMassEntityHandle OwnerEntity;
};

USTRUCT()
struct RECALLGRIDSELECTION_API FRecallGridCursorOwnerFragment : public FMassFragment
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere)
	FMassEntityHandle GridSelectionEntity;

	/** Entity showing the cursor, spawned from FRecallGridCursorOwnerConstSharedFragment::CursorActorEntityConfig. */
	UPROPERTY(VisibleAnywhere)
	FMassEntityHandle CursorEntity;

	UPROPERTY(VisibleAnywhere)
	bool bUseMousePosition = false;
	
	/** Cursor position in world space, as sent by the owning player. Only used while bUseMousePosition is true. */
	UPROPERTY(VisibleAnywhere)
	FVector CursorWorldPosition = FVector::ZeroVector;

	UPROPERTY(VisibleAnywhere)
	bool bHideCursor = false;
};

USTRUCT()
struct RECALLGRIDSELECTION_API FRecallGridCursorOwnerConstSharedFragment : public FMassConstSharedFragment
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, meta=(AllowedClasses="/Script/MassSpawner.MassEntityConfigAsset"))
	FSoftObjectPath GridSelectionEntityConfig;

	UPROPERTY(VisibleAnywhere, meta=(AllowedClasses="/Script/MassSpawner.MassEntityConfigAsset"))
	FSoftObjectPath CursorActorEntityConfig;

	UPROPERTY(VisibleAnywhere)
	bool bAllowDeselectGridCell = false;
};
