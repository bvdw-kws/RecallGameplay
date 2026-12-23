// Copyright (C) 2024 Van de Walle Bastien
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
// http://www.apache.org/licenses/LICENSE-2.0


#include "RecallRenderedProcessors.h"

#include "MassCommandBuffer.h"
#include "MassExecutionContext.h"
#include "Simulation/Controller/RecallControllerFragments.h"
#include "Simulation/Player/Camera/RecallPlayerCameraFragments.h"
#include "Simulation/Player/Camera/RecallPlayerCameraProcessorGroupTypes.h"
#include "Simulation/Representation/RecallActorRepresentationFragments.h"
#include "Simulation/Representation/RecallRenderedProcessorGroupTypes.h"
#include "Simulation/Transform/RecallTransformFragments.h"
#include "System/Actor/RecallActorSubsystem.h"
#include "System/Representation/RecallActorInterpolationSubsystem.h"
#include "Utility/Representation/RecallRenderFilterUtils.h"

//----------------------------------------------------------------------//
// URecallRenderedTagProcessor
//----------------------------------------------------------------------//
URecallRenderedTagProcessor::URecallRenderedTagProcessor()
	: ViewCameraQueries(*this)
	, NotRenderedQuery(*this)
	, RenderedQuery(*this)
{
	ExecutionFlags = static_cast<int32>(EProcessorExecutionFlags::All);
	ProcessingPhase = EMassProcessingPhase::FrameEnd;
	// The camera transform is final once the follow processor is done.
	ExecutionOrder.ExecuteAfter.Add(Recall::Camera::ProcessorGroupNames::Follow);
	ExecutionOrder.ExecuteInGroup = Recall::Representation::ProcessorGroupNames::RenderedTag;
}

void URecallRenderedTagProcessor::InitializeInternal(UObject& Owner, const TSharedRef<FMassEntityManager>& InEntityManager)
{
	Super::InitializeInternal(Owner, InEntityManager);
}

void URecallRenderedTagProcessor::ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager)
{
	ViewCameraQueries.ConfigureQueries();

	NotRenderedQuery.AddRequirement<FRecallTransformFragment>(EMassFragmentAccess::ReadOnly);
	NotRenderedQuery.AddRequirement<FRecallActorRepresentationFragment>(EMassFragmentAccess::ReadOnly);
	NotRenderedQuery.AddTagRequirement<FRecallCullableActorRepresentationTag>(EMassFragmentPresence::All);
	NotRenderedQuery.AddTagRequirement<FRecallRenderedTag>(EMassFragmentPresence::None);

	RenderedQuery.AddRequirement<FRecallTransformFragment>(EMassFragmentAccess::ReadOnly);
	RenderedQuery.AddRequirement<FRecallActorRepresentationFragment>(EMassFragmentAccess::ReadOnly);
	RenderedQuery.AddTagRequirement<FRecallCullableActorRepresentationTag>(EMassFragmentPresence::All);
	RenderedQuery.AddTagRequirement<FRecallRenderedTag>(EMassFragmentPresence::All);
}

void URecallRenderedTagProcessor::Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context)
{
	QUICK_SCOPE_CYCLE_COUNTER(Recall_Rendered_Tag);

	// Collect the area rendered by each view camera.
	FRecallCameraRenderFilter RenderFilter;
	ViewCameraQueries.AddViewCameras(Context, RenderFilter);

	// Without any view camera nothing is rendered, unless one of them is unfiltered (everything is rendered).

	auto ProcessEntities = [&RenderFilter](FMassEntityQuery& Query, FMassExecutionContext& Context, const bool bCurrentlyRendered)
	{
		Query.ForEachEntityChunk(Context, [&RenderFilter, bCurrentlyRendered](FMassExecutionContext& Context)
		{
			const TConstArrayView<FRecallTransformFragment> TransformList = Context.GetFragmentView<FRecallTransformFragment>();
			const TConstArrayView<FRecallActorRepresentationFragment> ActorList = Context.GetFragmentView<FRecallActorRepresentationFragment>();
			const bool bNeverCulled = Context.DoesArchetypeHaveTag<FRecallNeverCulledTag>();

			for (int32 EntityIndex = 0; EntityIndex < Context.GetNumEntities(); EntityIndex++)
			{
				const FRecallActorRepresentationFragment& ActorFragment = ActorList[EntityIndex];
				const FRecallTransformFragment& TransformFragment = TransformList[EntityIndex];

				// Attached actors would be left behind if we released the parent actor.
				const bool bHasAttachments = !ActorFragment.AttachmentActorHandles.IsEmpty();

				const bool bShouldBeRendered = bNeverCulled || bHasAttachments ||
					RenderFilter.IsVisible(TransformFragment.Position, bCurrentlyRendered);

				if (bShouldBeRendered == bCurrentlyRendered)
				{
					continue;
				}

				if (bShouldBeRendered)
				{
					Context.Defer().AddTag<FRecallRenderedTag>(Context.GetEntity(EntityIndex));
				}
				else
				{
					Context.Defer().RemoveTag<FRecallRenderedTag>(Context.GetEntity(EntityIndex));
				}
			}
		});
	};

	ProcessEntities(NotRenderedQuery, Context, false);
	ProcessEntities(RenderedQuery, Context, true);
}

//----------------------------------------------------------------------//
// URecallActorRepresentationCullingDeinitializer
//----------------------------------------------------------------------//
URecallActorRepresentationCullingDeinitializer::URecallActorRepresentationCullingDeinitializer()
	: EntityQuery(*this)
{
	ExecutionFlags = static_cast<int32>(EProcessorExecutionFlags::All);
	ObservedTypes.Add(FRecallRenderedTag::StaticStruct());
	ObservedOperations = EMassObservedOperationFlags::Remove;
}

void URecallActorRepresentationCullingDeinitializer::InitializeInternal(UObject& Owner, const TSharedRef<FMassEntityManager>& InEntityManager)
{
	Super::InitializeInternal(Owner, InEntityManager);
}

void URecallActorRepresentationCullingDeinitializer::ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager)
{
	EntityQuery.AddRequirement<FRecallActorRepresentationFragment>(EMassFragmentAccess::ReadWrite);
	EntityQuery.AddSubsystemRequirement<URecallActorSubsystem>(EMassFragmentAccess::ReadWrite);
	EntityQuery.AddTagRequirement<FRecallCullableActorRepresentationTag>(EMassFragmentPresence::All);
	EntityQuery.AddSubsystemRequirement<URecallActorInterpolationSubsystem>(EMassFragmentAccess::ReadWrite);
}

void URecallActorRepresentationCullingDeinitializer::Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context)
{
	QUICK_SCOPE_CYCLE_COUNTER(Recall_ActorRepresentation_CullingDeinitializer);

	EntityQuery.ForEachEntityChunk(Context, [](FMassExecutionContext& Context)
	{
		URecallActorSubsystem& ActorSystem = Context.GetMutableSubsystemChecked<URecallActorSubsystem>();
		URecallActorInterpolationSubsystem& ActorInterpolationSystem = Context.GetMutableSubsystemChecked<URecallActorInterpolationSubsystem>();

		const TArrayView<FRecallActorRepresentationFragment> ActorList = Context.GetMutableFragmentView<FRecallActorRepresentationFragment>();

		for (int32 EntityIndex = 0; EntityIndex < Context.GetNumEntities(); EntityIndex++)
		{
			FRecallActorRepresentationFragment& ActorFragment = ActorList[EntityIndex];

			ActorInterpolationSystem.ClearInterpolationCache(ActorFragment.ActorHandle);
			ActorSystem.ReleaseActor(ActorFragment.ActorHandle);
		}
	});
}
