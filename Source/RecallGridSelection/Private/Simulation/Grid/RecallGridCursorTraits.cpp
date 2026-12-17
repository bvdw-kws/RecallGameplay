// Copyright (C) 2024 Van de Walle Bastien
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
// http://www.apache.org/licenses/LICENSE-2.0


#include "Simulation/Grid/RecallGridCursorTraits.h"

#include "MassEntityTemplateRegistry.h"
#include "Simulation/Controller/RecallControllerFragments.h"
#include "Simulation/Controller/RecallControllerOwnedFragments.h"
#include "Simulation/Grid/RecallGridCursorFragments.h"
#include "Simulation/Transform/RecallTransformFragments.h"

//----------------------------------------------------------------------//
// URecallGridCursorTrait
//----------------------------------------------------------------------//
void URecallGridCursorTrait::BuildTemplate(FMassEntityTemplateBuildContext& BuildContext, const UWorld& World) const
{
	BuildContext.RequireFragment<FRecallTransformFragment>();
	
	BuildContext.AddFragment<FRecallGridSelectionFragment>();
	BuildContext.AddFragment<FRecallControllerOwnedFragment>();
}

//----------------------------------------------------------------------//
// URecallGridCursorEntityTrait
//----------------------------------------------------------------------//
void URecallGridCursorEntityTrait::BuildTemplate(FMassEntityTemplateBuildContext& BuildContext, const UWorld& World) const
{
	BuildContext.RequireFragment<FRecallTransformFragment>();

	BuildContext.AddFragment<FRecallGridCursorFragment>();
	BuildContext.AddFragment<FRecallControllerOwnedFragment>();
}

//----------------------------------------------------------------------//
// URecallGridCursorOwnerTrait
//----------------------------------------------------------------------//
void URecallGridCursorOwnerTrait::BuildTemplate(FMassEntityTemplateBuildContext& BuildContext, const UWorld& World) const
{
	FMassEntityManager& EntityManager = UE::Mass::Utils::GetEntityManagerChecked(World);
	
	BuildContext.RequireFragment<FRecallControllerFragment>();
	
	BuildContext.AddFragment<FRecallGridCursorOwnerFragment>();
	
	FRecallGridCursorOwnerConstSharedFragment SharedFragment;
	SharedFragment.GridSelectionEntityConfig = GridSelectionEntityConfig;
	SharedFragment.CursorActorEntityConfig = CursorActorEntityConfig;

	BuildContext.AddConstSharedFragment(EntityManager.GetOrCreateConstSharedFragment(SharedFragment));
}
