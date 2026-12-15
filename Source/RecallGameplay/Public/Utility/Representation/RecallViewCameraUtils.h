// Copyright (C) 2024 Van de Walle Bastien
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
// http://www.apache.org/licenses/LICENSE-2.0

#pragma once

#include "MassEntityQuery.h"

class UMassProcessor;
struct FMassExecutionContext;
struct FRecallCameraRenderFilter;

/**
 * Queries of the cameras of the view controllers (controllers with FRecallViewControllerTag), to filter what they see.
 * Shared by the processors filtering by view: culling, mirrors, debug drawing.
 * Must be a member of the processor, like a FMassEntityQuery.
 */
struct RECALLGAMEPLAY_API FRecallViewCameraQueries
{
public:
	explicit FRecallViewCameraQueries(UMassProcessor& Owner);

	/** Only for the UHT vtable helper constructor of the owner, like FMassEntityQuery. */
	FRecallViewCameraQueries() = default;

	FRecallViewCameraQueries(const FRecallViewCameraQueries&) = delete;
	FRecallViewCameraQueries& operator=(const FRecallViewCameraQueries&) = delete;

	/** To call from ConfigureQueries of the owner. */
	void ConfigureQueries();

	/** Adds the camera of each view controller to the filter. */
	void AddViewCameras(FMassExecutionContext& Context, FRecallCameraRenderFilter& RenderFilter);

private:
	/** Controllers that are a view, they give us the cameras to render around. */
	FMassEntityQuery ViewControllerQuery;

	/** Cameras, filtered to the ones of the view controllers. */
	FMassEntityQuery CameraQuery;

	/** Scratch data, reset every call so the allocation is reused. */
	TSet<FMassEntityHandle> ViewCameraEntities;
};
