// Copyright (C) 2024 Van de Walle Bastien
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
// http://www.apache.org/licenses/LICENSE-2.0


#include "Utility/Representation/RecallViewCameraUtils.h"

#include "MassExecutionContext.h"
#include "Simulation/Controller/RecallControllerFragments.h"
#include "Simulation/Player/Camera/RecallPlayerCameraFragments.h"
#include "Simulation/Transform/RecallTransformFragments.h"
#include "Utility/Representation/RecallRenderFilterUtils.h"

FRecallViewCameraQueries::FRecallViewCameraQueries(UMassProcessor& Owner)
	: ViewControllerQuery(Owner)
	, CameraQuery(Owner)
{
}

void FRecallViewCameraQueries::ConfigureQueries()
{
	ViewControllerQuery.AddRequirement<FRecallControllerFragment>(EMassFragmentAccess::ReadOnly);
	ViewControllerQuery.AddTagRequirement<FRecallViewControllerTag>(EMassFragmentPresence::All);

	CameraQuery.AddRequirement<FRecallTransformFragment>(EMassFragmentAccess::ReadOnly);
	CameraQuery.AddRequirement<FRecallPlayerCameraFragment>(EMassFragmentAccess::ReadOnly);
	CameraQuery.AddConstSharedRequirement<FRecallPlayerCameraSharedFragment>();
}

void FRecallViewCameraQueries::AddViewCameras(FMassExecutionContext& Context, FRecallCameraRenderFilter& RenderFilter)
{
	ViewCameraEntities.Reset();

	ViewControllerQuery.ForEachEntityChunk(Context, [this](FMassExecutionContext& QueryContext)
	{
		const TConstArrayView<FRecallControllerFragment> ControllerList = QueryContext.GetFragmentView<FRecallControllerFragment>();

		for (int32 EntityIndex = 0; EntityIndex < QueryContext.GetNumEntities(); EntityIndex++)
		{
			const FRecallControllerFragment& ControllerFragment = ControllerList[EntityIndex];
			if (ControllerFragment.CameraEntity.IsSet())
			{
				ViewCameraEntities.Add(ControllerFragment.CameraEntity);
			}
		}
	});

	CameraQuery.ForEachEntityChunk(Context, [this, &RenderFilter](FMassExecutionContext& QueryContext)
	{
		const FRecallPlayerCameraSharedFragment& CameraSharedFragment = QueryContext.GetConstSharedFragment<FRecallPlayerCameraSharedFragment>();
		const TConstArrayView<FRecallTransformFragment> TransformList = QueryContext.GetFragmentView<FRecallTransformFragment>();
		const TConstArrayView<FRecallPlayerCameraFragment> CameraList = QueryContext.GetFragmentView<FRecallPlayerCameraFragment>();

		for (int32 EntityIndex = 0; EntityIndex < QueryContext.GetNumEntities(); EntityIndex++)
		{
			if (!ViewCameraEntities.Contains(QueryContext.GetEntity(EntityIndex)))
			{
				continue;
			}

			const FRecallTransformFragment& TransformFragment = TransformList[EntityIndex];
			const FRecallPlayerCameraFragment& CameraFragment = CameraList[EntityIndex];
			RenderFilter.AddCamera(TransformFragment.Position, CameraSharedFragment.Settings, CameraFragment.RenderBoxScale);
		}
	});
}
