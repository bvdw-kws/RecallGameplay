// Copyright (C) 2024 Van de Walle Bastien
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
// http://www.apache.org/licenses/LICENSE-2.0


#include "RecallGridCursorProcessors.h"

#include "Actor/Interface/RecallGridCursorActorInterface.h"
#include "Actor/Interface/RecallGridSelectionActorInterface.h"
#include "Desync/RecallDesyncLog.h"
#include "Entity/RecallGridCursorSpawnCommand.h"
#include "Entity/RecallGridSelectionSpawnCommand.h"
#include "Input/RecallGridSelectionInputTypes.h"
#include "MassEntityView.h"
#include "MassExecutionContext.h"
#include "Simulation/Controller/RecallControllerFragments.h"
#include "Simulation/GameplayTag/RecallGameplayTagFragments.h"
#include "Simulation/Grid/RecallGridCursorFragments.h"
#include "Simulation/Grid/RecallGridSelectionProcessorGroupTypes.h"
#include "Simulation/Player/Camera/RecallPlayerCameraProcessorGroupTypes.h"
#include "Simulation/Representation/RecallActorRepresentationFragments.h"
#include "Simulation/Representation/RecallRenderedProcessorGroupTypes.h"
#include "Simulation/StateTree/RecallStateTreeProcessorGroupTypes.h"
#include "Simulation/Transform/RecallTransformFragments.h"
#include "System/Actor/RecallActorSubsystem.h"
#include "System/Entity/RecallEntityAsyncSpawnSubsystem.h"
#include "System/Grid/RecallGridSelectionSubsystem.h"
#include "System/Input/RecallInputQueueSubsystem.h"
#include "Utility/GameplayTag/RecallGameplayTagUtils.h"
#include "Utility/Grid/RecallGridCursorUtils.h"

//----------------------------------------------------------------------//
// URecallGridCursorOwnerInitializer
//----------------------------------------------------------------------//
URecallGridCursorOwnerInitializer::URecallGridCursorOwnerInitializer()
	: EntityQuery(*this)
{
	ExecutionFlags = static_cast<int32>(EProcessorExecutionFlags::All);
	ObservedTypes.Add(FRecallGridCursorOwnerFragment::StaticStruct());
	ObservedOperations = EMassObservedOperationFlags::Add;
}

void URecallGridCursorOwnerInitializer::InitializeInternal(UObject& Owner, const TSharedRef<FMassEntityManager>& InEntityManager)
{
	Super::InitializeInternal(Owner, InEntityManager);
}

void URecallGridCursorOwnerInitializer::ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager)
{
	EntityQuery.AddRequirement<FRecallGridCursorOwnerFragment>(EMassFragmentAccess::ReadWrite);
	EntityQuery.AddConstSharedRequirement<FRecallGridCursorOwnerConstSharedFragment>();
	EntityQuery.AddSubsystemRequirement<URecallEntityAsyncSpawnSubsystem>(EMassFragmentAccess::ReadWrite);
}

void URecallGridCursorOwnerInitializer::Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context)
{
	EntityQuery.ForEachEntityChunk(Context, [](FMassExecutionContext& Context)
	{
		const auto& GridCursorOwnerConstSharedFragment = Context.GetConstSharedFragment<FRecallGridCursorOwnerConstSharedFragment>();
		const FSoftObjectPath& SelectionEntityConfig = GridCursorOwnerConstSharedFragment.GridSelectionEntityConfig;
		const FSoftObjectPath& CursorActorEntityConfig = GridCursorOwnerConstSharedFragment.CursorActorEntityConfig;
		if (SelectionEntityConfig.IsNull() && CursorActorEntityConfig.IsNull())
		{
			return;
		}

		auto& AsyncSpawnSystem = Context.GetMutableSubsystemChecked<URecallEntityAsyncSpawnSubsystem>();

		for (int32 EntityIndex = 0; EntityIndex < Context.GetNumEntities(); EntityIndex++)
		{
			const FMassEntityHandle Entity = Context.GetEntity(EntityIndex);

			// Spawn selection entity
			if (!SelectionEntityConfig.IsNull())
			{
				FRecallEntityAsyncSpawnParameters SpawnParams;
				SpawnParams.EntityCount = 1;
				SpawnParams.SpawnCommand.InitializeAs<FRecallGridSelectionSpawnCommand>();

				FRecallGridSelectionSpawnCommand& SpawnCommand = SpawnParams.SpawnCommand.GetMutable<FRecallGridSelectionSpawnCommand>();
				SpawnCommand.SelectionOwnerEntity = Entity;

				AsyncSpawnSystem.SpawnEntityAsync(SelectionEntityConfig, FVector::ZeroVector, FQuat::Identity, SpawnParams);
			}

			// Spawn cursor entity, destroyed with its owner
			if (!CursorActorEntityConfig.IsNull())
			{
				FRecallEntityAsyncSpawnParameters SpawnParams;
				SpawnParams.EntityCount = 1;
				SpawnParams.SpawnCommand.InitializeAs<FRecallGridCursorSpawnCommand>();

				FRecallGridCursorSpawnCommand& SpawnCommand = SpawnParams.SpawnCommand.GetMutable<FRecallGridCursorSpawnCommand>();
				SpawnCommand.CursorOwnerEntity = Entity;

				AsyncSpawnSystem.SpawnEntityAsync(CursorActorEntityConfig, FVector::ZeroVector, FQuat::Identity, SpawnParams);
			}

#if RECALL_DESYNC_LOG
			RECALL_DESYNC_LOG_STR(Context.GetWorld(), "Cursor Spawn",
				FString::Printf(TEXT("Cursor spawned by: %s"), *Entity.DebugGetDescription()));
#endif // RECALL_DESYNC_LOG
		}
	});
}

//----------------------------------------------------------------------//
// URecallGridCursorOwnerDeinitializer
//----------------------------------------------------------------------//
URecallGridCursorOwnerDeinitializer::URecallGridCursorOwnerDeinitializer()
	: EntityQuery(*this)
{
	ExecutionFlags = static_cast<int32>(EProcessorExecutionFlags::All);
	ObservedTypes.Add(FRecallGridCursorOwnerFragment::StaticStruct());
	ObservedOperations = EMassObservedOperationFlags::Remove;
}

void URecallGridCursorOwnerDeinitializer::InitializeInternal(UObject& Owner, const TSharedRef<FMassEntityManager>& InEntityManager)
{
	Super::InitializeInternal(Owner, InEntityManager);
}

void URecallGridCursorOwnerDeinitializer::ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager)
{
	EntityQuery.AddRequirement<FRecallGridCursorOwnerFragment>(EMassFragmentAccess::ReadWrite);
}

void URecallGridCursorOwnerDeinitializer::Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context)
{
	EntityQuery.ForEachEntityChunk(Context, [](FMassExecutionContext& Context)
	{
		const TArrayView<FRecallGridCursorOwnerFragment> CursorOwnerList = Context.GetMutableFragmentView<FRecallGridCursorOwnerFragment>();

		for (int32 EntityIndex = 0; EntityIndex < Context.GetNumEntities(); EntityIndex++)
		{
			FRecallGridCursorOwnerFragment& CursorOwnerFragment = CursorOwnerList[EntityIndex];
			
			// Clean up selection entity
			if (CursorOwnerFragment.GridSelectionEntity.IsSet())
			{
				Context.Defer().DestroyEntity(CursorOwnerFragment.GridSelectionEntity);
				CursorOwnerFragment.GridSelectionEntity.Reset();
			}

			// Clean up cursor entity
			if (CursorOwnerFragment.CursorEntity.IsSet())
			{
				Context.Defer().DestroyEntity(CursorOwnerFragment.CursorEntity);
				CursorOwnerFragment.CursorEntity.Reset();
			}
		}
	});
}

//----------------------------------------------------------------------//
// URecallGridSelectionInitializer
//----------------------------------------------------------------------//
URecallGridSelectionInitializer::URecallGridSelectionInitializer()
	: EntityQuery(*this)
{
	ExecutionFlags = static_cast<int32>(EProcessorExecutionFlags::All);
	ObservedTypes.Add(FRecallGridSelectionFragment::StaticStruct());
	ObservedOperations = EMassObservedOperationFlags::Add;
}

void URecallGridSelectionInitializer::InitializeInternal(UObject& Owner, const TSharedRef<FMassEntityManager>& InEntityManager)
{
	Super::InitializeInternal(Owner, InEntityManager);
}

void URecallGridSelectionInitializer::ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager)
{
	EntityQuery.AddRequirement<FRecallGridSelectionFragment>(EMassFragmentAccess::ReadWrite);
	EntityQuery.AddSubsystemRequirement<URecallGridSelectionSubsystem>(EMassFragmentAccess::ReadOnly);
}

void URecallGridSelectionInitializer::Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context)
{
	EntityQuery.ForEachEntityChunk(Context, [](FMassExecutionContext& Context)
	{
		const auto& GridSelectionSystem = Context.GetSubsystemChecked<URecallGridSelectionSubsystem>();
		
		const TArrayView<FRecallGridSelectionFragment> CursorList = Context.GetMutableFragmentView<FRecallGridSelectionFragment>();

		for (int32 EntityIndex = 0; EntityIndex < Context.GetNumEntities(); EntityIndex++)
		{
			FRecallGridSelectionFragment& CursorFragment = CursorList[EntityIndex];
			CursorFragment.GridCellIndex = GridSelectionSystem.GetDefaultGridCellIndex();
		}
	});
}

//----------------------------------------------------------------------//
// URecallGridCursorOwnerInputProcessor
//----------------------------------------------------------------------//
URecallGridCursorOwnerInputProcessor::URecallGridCursorOwnerInputProcessor()
	: EntityQuery(*this)
{
	ExecutionFlags = static_cast<int32>(EProcessorExecutionFlags::All);
	ProcessingPhase = EMassProcessingPhase::PrePhysics;
	ExecutionOrder.ExecuteInGroup = Recall::GridSelection::ProcessorGroupNames::PrePhysics::CursorInput;
	ExecutionOrder.ExecuteBefore.Add(Recall::StateTree::ProcessorGroupNames::StateTreeStart);
	ExecutionOrder.ExecuteBefore.Add(Recall::StateTree::ProcessorGroupNames::StateTreeUpdate);
}

void URecallGridCursorOwnerInputProcessor::InitializeInternal(UObject& Owner, const TSharedRef<FMassEntityManager>& InEntityManager)
{
	Super::InitializeInternal(Owner, InEntityManager);
}

void URecallGridCursorOwnerInputProcessor::ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager)
{
	EntityQuery.AddRequirement<FRecallGridCursorOwnerFragment>(EMassFragmentAccess::ReadWrite);
	EntityQuery.AddRequirement<FRecallControllerFragment>(EMassFragmentAccess::ReadOnly);
	EntityQuery.AddConstSharedRequirement<FRecallGridCursorOwnerConstSharedFragment>();
	EntityQuery.AddSubsystemRequirement<URecallInputQueueSubsystem>(EMassFragmentAccess::ReadOnly);
	EntityQuery.AddSubsystemRequirement<URecallGridSelectionSubsystem>(EMassFragmentAccess::ReadOnly);
}

void URecallGridCursorOwnerInputProcessor::Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context)
{
	QUICK_SCOPE_CYCLE_COUNTER(Recall_GridCursorOwnerInput_Execute);

	EntityQuery.ForEachEntityChunk(Context,
		[](FMassExecutionContext& Context)
	{
		const FMassEntityManager& EntityManager = Context.GetEntityManagerChecked();
			
		const auto& GridSelectionSystem = Context.GetSubsystemChecked<URecallGridSelectionSubsystem>();
		const auto& InputQueueSystem = Context.GetSubsystemChecked<URecallInputQueueSubsystem>();

		const auto& CursorOwnerConstSharedFragment = Context.GetConstSharedFragment<FRecallGridCursorOwnerConstSharedFragment>();
	
		const TArrayView<FRecallGridCursorOwnerFragment> CursorOwnerList = Context.GetMutableFragmentView<FRecallGridCursorOwnerFragment>();
		const TConstArrayView<FRecallControllerFragment> ControllerList = Context.GetFragmentView<FRecallControllerFragment>();

		for (int32 EntityIndex = 0; EntityIndex < Context.GetNumEntities(); EntityIndex++)
		{
			const FRecallControllerFragment& ControllerFragment = ControllerList[EntityIndex];

			FRecallInput Input;
			if (!InputQueueSystem.GetFrameInput(ControllerFragment.ControllerID, Input))
			{
				continue;
			}

			const FRecallGridSelectionInputCommand GridSelectionInput(Input.Options);
			if (!GridSelectionInput.IsValid())
			{
				continue;
			}

			FRecallGridCursorOwnerFragment& CursorOwnerFragment = CursorOwnerList[EntityIndex];
			CursorOwnerFragment.bUseMousePosition = true;
			
			if (!EntityManager.IsEntityValid(CursorOwnerFragment.GridSelectionEntity))
			{
				continue;
			}
			
			const int32 SelectedGridCellIndex = GridSelectionSystem.GetGridCellIndex(GridSelectionInput.GridPosition);
			
			const FMassEntityView CursorView(EntityManager, CursorOwnerFragment.GridSelectionEntity);
			auto& CursorFragment = CursorView.GetFragmentData<FRecallGridSelectionFragment>();
					
			if (GridSelectionInput.IsSelect())
			{
				CursorFragment.GridCellIndex = SelectedGridCellIndex;
			}
			else if (CursorOwnerConstSharedFragment.bAllowDeselectGridCell && GridSelectionInput.IsDeselect())
			{
				if (CursorFragment.GridCellIndex == SelectedGridCellIndex)
				{
					CursorFragment.GridCellIndex = INDEX_NONE;
				}
			}
		}
	});
}

//----------------------------------------------------------------------//
// URecallGridSelectionPositionProcessor
//----------------------------------------------------------------------//
URecallGridSelectionPositionProcessor::URecallGridSelectionPositionProcessor()
	: EntityQuery(*this)
{
	ExecutionFlags = static_cast<int32>(EProcessorExecutionFlags::All);
	ProcessingPhase = EMassProcessingPhase::FrameEnd;
	ExecutionOrder.ExecuteInGroup = Recall::GridSelection::ProcessorGroupNames::FrameEnd::SelectionPosition;
	ExecutionOrder.ExecuteBefore.Add(Recall::GridSelection::ProcessorGroupNames::FrameEnd::CursorPosition);
	ExecutionOrder.ExecuteBefore.Add(Recall::Representation::ProcessorGroupNames::RenderedTag);
}

void URecallGridSelectionPositionProcessor::InitializeInternal(UObject& Owner, const TSharedRef<FMassEntityManager>& InEntityManager)
{
	Super::InitializeInternal(Owner, InEntityManager);
}

void URecallGridSelectionPositionProcessor::ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager)
{
	EntityQuery.AddRequirement<FRecallTransformFragment>(EMassFragmentAccess::ReadWrite);
	EntityQuery.AddRequirement<FRecallGridSelectionFragment>(EMassFragmentAccess::ReadOnly);
	EntityQuery.AddSubsystemRequirement<URecallGridSelectionSubsystem>(EMassFragmentAccess::ReadOnly);
}

void URecallGridSelectionPositionProcessor::Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context)
{
	QUICK_SCOPE_CYCLE_COUNTER(Recall_GridSelectionPosition_Execute);

	EntityQuery.ForEachEntityChunk(Context,
		[](FMassExecutionContext& Context)
	{
		const auto& GridSelectionSystem = Context.GetSubsystemChecked<URecallGridSelectionSubsystem>();
	
		const TArrayView<FRecallTransformFragment> TransformList = Context.GetMutableFragmentView<FRecallTransformFragment>();
		const TConstArrayView<FRecallGridSelectionFragment> CursorList = Context.GetFragmentView<FRecallGridSelectionFragment>();

		for (int32 EntityIndex = 0; EntityIndex < Context.GetNumEntities(); EntityIndex++)
		{
			const FRecallGridSelectionFragment& CursorFragment = CursorList[EntityIndex];

			// Mouse the cursor to the selected cell
			FRecallTransformFragment& TransformFragment = TransformList[EntityIndex];
			TransformFragment.Position = GridSelectionSystem.GetGridCellPosition(CursorFragment.GridCellIndex);
		}
	});
}

//----------------------------------------------------------------------//
// URecallGridSelectionRepresentationProcessor
//----------------------------------------------------------------------//
URecallGridSelectionRepresentationProcessor::URecallGridSelectionRepresentationProcessor()
	: EntityQuery(*this)
{
	ExecutionFlags = static_cast<int32>(EProcessorExecutionFlags::All);
	ProcessingPhase = EMassProcessingPhase::Render;
	bRequiresGameThreadExecution = true;
}

void URecallGridSelectionRepresentationProcessor::InitializeInternal(UObject& Owner, const TSharedRef<FMassEntityManager>& InEntityManager)
{
	Super::InitializeInternal(Owner, InEntityManager);
}

void URecallGridSelectionRepresentationProcessor::ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager)
{
	EntityQuery.AddRequirement<FRecallActorRepresentationFragment>(EMassFragmentAccess::ReadOnly);
	EntityQuery.AddRequirement<FRecallGridSelectionFragment>(EMassFragmentAccess::ReadOnly);
	EntityQuery.AddSubsystemRequirement<URecallGridSelectionSubsystem>(EMassFragmentAccess::ReadOnly);
	EntityQuery.AddSubsystemRequirement<URecallActorSubsystem>(EMassFragmentAccess::ReadOnly);
}

void URecallGridSelectionRepresentationProcessor::Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context)
{
	QUICK_SCOPE_CYCLE_COUNTER(Recall_GridSelection_Representation);

	EntityQuery.ForEachEntityChunk(Context, [](FMassExecutionContext& Context)
	{
		const auto& ActorSystem = Context.GetSubsystemChecked<URecallActorSubsystem>();
		const auto& GridSelectionSystem = Context.GetSubsystemChecked<URecallGridSelectionSubsystem>();
	
		const TConstArrayView<FRecallActorRepresentationFragment> ActorList = Context.GetFragmentView<FRecallActorRepresentationFragment>();
		const TConstArrayView<FRecallGridSelectionFragment> CursorList = Context.GetFragmentView<FRecallGridSelectionFragment>();

		for (int32 EntityIndex = 0; EntityIndex < Context.GetNumEntities(); EntityIndex++)
		{
			const FRecallActorRepresentationFragment& ActorFragment = ActorList[EntityIndex];

			const TWeakObjectPtr<AActor> Actor = ActorSystem.GetActor(ActorFragment.ActorHandle);
			if (!Actor.IsValid() || !Actor->GetClass()->ImplementsInterface(URecallGridSelectionActorInterface::StaticClass()))
			{
				continue;
			}

			const FRecallGridSelectionFragment& CursorFragment = CursorList[EntityIndex];
			const bool bIsEmptyCell = GridSelectionSystem.IsEmptyCell(CursorFragment.GridCellIndex);
			
			IRecallGridSelectionActorInterface::Execute_SetSelectedCellIsEmpty(Actor.Get(), bIsEmptyCell);
		}
	});
}

//----------------------------------------------------------------------//
// URecallGridCursorPositionProcessor
//----------------------------------------------------------------------//
URecallGridCursorPositionProcessor::URecallGridCursorPositionProcessor()
	: EntityQuery(*this)
{
	ExecutionFlags = static_cast<int32>(EProcessorExecutionFlags::All);
	ProcessingPhase = EMassProcessingPhase::FrameEnd;
	ExecutionOrder.ExecuteInGroup = Recall::GridSelection::ProcessorGroupNames::FrameEnd::CursorPosition;
}

void URecallGridCursorPositionProcessor::InitializeInternal(UObject& Owner, const TSharedRef<FMassEntityManager>& InEntityManager)
{
	Super::InitializeInternal(Owner, InEntityManager);
}

void URecallGridCursorPositionProcessor::ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager)
{
	EntityQuery.AddRequirement<FRecallGridCursorOwnerFragment>(EMassFragmentAccess::ReadWrite);
	EntityQuery.AddRequirement<FRecallControllerFragment>(EMassFragmentAccess::ReadOnly);
	EntityQuery.AddSubsystemRequirement<URecallInputQueueSubsystem>(EMassFragmentAccess::ReadOnly);
}

void URecallGridCursorPositionProcessor::Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context)
{
	QUICK_SCOPE_CYCLE_COUNTER(Recall_GridCursorPosition_Execute);

	EntityQuery.ForEachEntityChunk(Context, [](FMassExecutionContext& Context)
	{
		const auto& InputQueueSystem = Context.GetSubsystemChecked<URecallInputQueueSubsystem>();

		const TArrayView<FRecallGridCursorOwnerFragment> CursorOwnerList = Context.GetMutableFragmentView<FRecallGridCursorOwnerFragment>();
		const TConstArrayView<FRecallControllerFragment> ControllerList = Context.GetFragmentView<FRecallControllerFragment>();

		for (int32 EntityIndex = 0; EntityIndex < Context.GetNumEntities(); EntityIndex++)
		{
			const FRecallControllerFragment& ControllerFragment = ControllerList[EntityIndex];

			FRecallGridCursorOwnerFragment& CursorOwnerFragment = CursorOwnerList[EntityIndex];
			
			// Try to get mouse position from input
			FRecallInput Input;
			if (InputQueueSystem.GetFrameInput(ControllerFragment.ControllerID, Input))
			{
				CursorOwnerFragment.CursorWorldPosition = Input.MouseWorldPosition;
			}
		}
	});
}

//----------------------------------------------------------------------//
// URecallGridCursorEntityProcessor
//----------------------------------------------------------------------//
URecallGridCursorEntityProcessor::URecallGridCursorEntityProcessor()
	: EntityQuery(*this)
{
	ExecutionFlags = static_cast<int32>(EProcessorExecutionFlags::All);
	ProcessingPhase = EMassProcessingPhase::FrameEnd;
	ExecutionOrder.ExecuteAfter.Add(Recall::GridSelection::ProcessorGroupNames::FrameEnd::CursorPosition);
	ExecutionOrder.ExecuteAfter.Add(Recall::GridSelection::ProcessorGroupNames::FrameEnd::SelectionPosition);
	ExecutionOrder.ExecuteBefore.Add(Recall::Camera::ProcessorGroupNames::Follow);
	ExecutionOrder.ExecuteBefore.Add(Recall::Representation::ProcessorGroupNames::RenderedTag);
}

void URecallGridCursorEntityProcessor::InitializeInternal(UObject& Owner, const TSharedRef<FMassEntityManager>& InEntityManager)
{
	Super::InitializeInternal(Owner, InEntityManager);
}

void URecallGridCursorEntityProcessor::ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager)
{
	EntityQuery.AddRequirement<FRecallGridCursorFragment>(EMassFragmentAccess::ReadOnly);
	EntityQuery.AddRequirement<FRecallTransformFragment>(EMassFragmentAccess::ReadWrite);
	EntityQuery.AddRequirement<FRecallActorRepresentationFragment>(EMassFragmentAccess::ReadWrite, EMassFragmentPresence::Optional);
	EntityQuery.AddSubsystemRequirement<URecallGridSelectionSubsystem>(EMassFragmentAccess::ReadOnly);
}

static FVector GetSelectionPosition(const FMassEntityManager& EntityManager,
	const URecallGridSelectionSubsystem& GridSelectionSystem, const FMassEntityHandle& GridSelectionEntity)
{
	if (EntityManager.IsEntityValid(GridSelectionEntity))
	{
		const FMassEntityView SelectionView(EntityManager, GridSelectionEntity);
		if (const auto* SelectionFragmentPtr = SelectionView.GetFragmentDataPtr<FRecallGridSelectionFragment>())
		{
			return GridSelectionSystem.GetGridCellPosition(SelectionFragmentPtr->GridCellIndex);
		}
	}

	// The grid selection entity is spawned asynchronously and may not be valid yet (e.g. on the
	// first frames after level start). Fall back to the default cell so the cursor doesn't
	// sit at the world origin until the entity exists and/or the player provides input.
	return GridSelectionSystem.GetGridCellPosition(GridSelectionSystem.GetDefaultGridCellIndex());
}

void URecallGridCursorEntityProcessor::Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context)
{
	QUICK_SCOPE_CYCLE_COUNTER(Recall_GridCursorEntity_Execute);

	// Deterministic: the entities are always iterated in the same order.
	int32 CursorIndex = 0;

	EntityQuery.ForEachEntityChunk(Context, [&CursorIndex](FMassExecutionContext& Context)
	{
		const FMassEntityManager& EntityManager = Context.GetEntityManagerChecked();
		const auto& GridSelectionSystem = Context.GetSubsystemChecked<URecallGridSelectionSubsystem>();

		const TConstArrayView<FRecallGridCursorFragment> CursorList = Context.GetFragmentView<FRecallGridCursorFragment>();
		const TArrayView<FRecallTransformFragment> TransformList = Context.GetMutableFragmentView<FRecallTransformFragment>();
		const TArrayView<FRecallActorRepresentationFragment> ActorList = Context.GetMutableFragmentView<FRecallActorRepresentationFragment>();

		for (int32 EntityIndex = 0; EntityIndex < Context.GetNumEntities(); EntityIndex++)
		{
			const FRecallGridCursorFragment& CursorFragment = CursorList[EntityIndex];
			if (!EntityManager.IsEntityValid(CursorFragment.OwnerEntity))
			{
				continue;
			}

			const FMassEntityView OwnerView(EntityManager, CursorFragment.OwnerEntity);
			const auto* CursorOwnerFragment = OwnerView.GetFragmentDataPtr<FRecallGridCursorOwnerFragment>();
			if (!CursorOwnerFragment)
			{
				continue;
			}

			const FVector SelectionPosition = GetSelectionPosition(EntityManager, GridSelectionSystem,
				CursorOwnerFragment->GridSelectionEntity);

			FRecallTransformFragment& TransformFragment = TransformList[EntityIndex];
			TransformFragment.Position = Recall::GridSelection::Utils::GetCursorPosition(SelectionPosition,
				CursorOwnerFragment->bUseMousePosition, CursorOwnerFragment->CursorWorldPosition, CursorIndex++);

			if (ActorList.IsValidIndex(EntityIndex))
			{
				FRecallActorRepresentationFragment& ActorFragment = ActorList[EntityIndex];
				ActorFragment.bHideActor = CursorOwnerFragment->bHideCursor;
			}
		}
	});
}

//----------------------------------------------------------------------//
// URecallGridCursorRepresentationProcessor
//----------------------------------------------------------------------//
URecallGridCursorRepresentationProcessor::URecallGridCursorRepresentationProcessor()
	: EntityQuery(*this)
{
	ExecutionFlags = static_cast<int32>(EProcessorExecutionFlags::All);
	ProcessingPhase = EMassProcessingPhase::Render;
	bRequiresGameThreadExecution = true;
}

void URecallGridCursorRepresentationProcessor::InitializeInternal(UObject& Owner, const TSharedRef<FMassEntityManager>& InEntityManager)
{
	Super::InitializeInternal(Owner, InEntityManager);
}

void URecallGridCursorRepresentationProcessor::ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager)
{
	EntityQuery.AddRequirement<FRecallGridCursorFragment>(EMassFragmentAccess::None, EMassFragmentPresence::All);
	EntityQuery.AddRequirement<FRecallGameplayTagFragment>(EMassFragmentAccess::ReadOnly);
	EntityQuery.AddRequirement<FRecallActorRepresentationFragment>(EMassFragmentAccess::ReadOnly);
	EntityQuery.AddSubsystemRequirement<URecallActorSubsystem>(EMassFragmentAccess::ReadOnly);
}

void URecallGridCursorRepresentationProcessor::Execute(FMassEntityManager& EntityManager,
	FMassExecutionContext& Context)
{
	QUICK_SCOPE_CYCLE_COUNTER(Recall_GridCursor_Representation);

	EntityQuery.ForEachEntityChunk(Context, [](FMassExecutionContext& Context)
	{
		const auto& ActorSystem = Context.GetSubsystemChecked<URecallActorSubsystem>();

		const TConstArrayView<FRecallGameplayTagFragment> GameplayTagList = Context.GetFragmentView<FRecallGameplayTagFragment>();
		const TConstArrayView<FRecallActorRepresentationFragment> ActorList = Context.GetFragmentView<FRecallActorRepresentationFragment>();

		for (int32 EntityIndex = 0; EntityIndex < Context.GetNumEntities(); EntityIndex++)
		{
			// The faction tags of the owner, added by FRecallGridCursorSpawnCommand. First returns an empty tag if there are none.
			const FRecallGameplayTagFragment& GameplayTagFragment = GameplayTagList[EntityIndex];
			const FGameplayTag FactionTag = Recall::GameplayTag::Utils::GetFactionTags(GameplayTagFragment.GameplayTagCountMap).First();
			if (!FactionTag.IsValid())
			{
				continue;
			}

			const FRecallActorRepresentationFragment& ActorFragment = ActorList[EntityIndex];
			const TWeakObjectPtr<AActor> CursorActor = ActorSystem.GetActor(ActorFragment.ActorHandle);
			if (CursorActor.IsValid() && CursorActor->GetClass()->ImplementsInterface(URecallGridCursorActorInterface::StaticClass()))
			{
				IRecallGridCursorActorInterface::Execute_SetOwnerFaction(CursorActor.Get(), FactionTag);
			}
		}
	});
}
