// Copyright (C) 2024 Van de Walle Bastien
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
// http://www.apache.org/licenses/LICENSE-2.0


#include "RecallGridCursorSpawnCommand.h"

#include "MassEntityManager.h"
#include "MassEntityView.h"
#include "Simulation/Controller/RecallControllerFragments.h"
#include "Simulation/Controller/RecallControllerOwnedFragments.h"
#include "Simulation/GameplayTag/RecallGameplayTagFragments.h"
#include "Simulation/Grid/RecallGridCursorFragments.h"
#include "Utility/GameplayTag/RecallGameplayTagUtils.h"

void FRecallGridCursorSpawnCommand::OnSpawn(FMassEntityManager& System, const TArray<FMassEntityHandle>& Entities) const
{
	// The owner may have been destroyed while the cursor was spawning.
	if (!System.IsEntityValid(CursorOwnerEntity) || !ensure(Entities.Num() == 1))
	{
		System.BatchDestroyEntities(Entities);
		return;
	}

	const FMassEntityHandle CursorEntity = Entities[0];

	const FMassEntityView CursorView(System, CursorEntity);
	FRecallGridCursorFragment* CursorFragment = CursorView.GetFragmentDataPtr<FRecallGridCursorFragment>();
	if (!ensureMsgf(CursorFragment, TEXT("The cursor entity config must have the RE Grid Cursor trait")))
	{
		System.BatchDestroyEntities(Entities);
		return;
	}
	CursorFragment->OwnerEntity = CursorOwnerEntity;

	const FMassEntityView CursorOwnerView(System, CursorOwnerEntity);
	const auto& ControllerFragment = CursorOwnerView.GetFragmentData<FRecallControllerFragment>();
	auto& ControllerOwnedFragment = CursorView.GetFragmentData<FRecallControllerOwnedFragment>();
	ControllerOwnedFragment.ControllerID = ControllerFragment.ControllerID;

	// Same faction as the owner, so the cursor actor shows its color.
	FRecallGameplayTagFragment* GameplayTagFragment = CursorView.GetFragmentDataPtr<FRecallGameplayTagFragment>();
	const FRecallGameplayTagFragment* OwnerGameplayTagFragment = CursorOwnerView.GetFragmentDataPtr<FRecallGameplayTagFragment>();
	if (GameplayTagFragment && OwnerGameplayTagFragment)
	{
		const FGameplayTagContainer FactionTags = Recall::GameplayTag::Utils::GetFactionTags(
			OwnerGameplayTagFragment->GameplayTagCountMap);
		GameplayTagFragment->GameplayTagCountMap.AddTags(FactionTags);
	}

	auto& CursorOwnerFragment = CursorOwnerView.GetFragmentData<FRecallGridCursorOwnerFragment>();
	CursorOwnerFragment.CursorEntity = CursorEntity;
}
