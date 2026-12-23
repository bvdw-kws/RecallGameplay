// Copyright (C) 2024 Van de Walle Bastien
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
// http://www.apache.org/licenses/LICENSE-2.0

#pragma once

#include "CoreMinimal.h"

struct FRecallPlayerCameraSettings;

/**
 * Filters positions using the render settings of the player cameras.
 * Only depends on the data it is given, so it can be used by the simulation and by the representation.
 * Without any camera nothing is visible, unless one of them is unfiltered (everything is visible).
 */
struct RECALLGAMEPLAY_API FRecallCameraRenderFilter
{
public:
	/** @param RenderBoxScale Multiplies the extent of the render box, not its hysteresis margin. */
	void AddCamera(const FVector& CameraPosition, const FRecallPlayerCameraSettings& Settings, float RenderBoxScale = 1.0f);

	/** Removes all the cameras, keeping the allocated memory so the filter can be reused every frame. */
	void Reset();

	/** @param bWasVisible Uses the bigger hysteresis box, to avoid flickering at the border. */
	bool IsVisible(const FVector& Position, bool bWasVisible) const;

	/** Whether a camera is unfiltered: everything is visible. */
	bool RendersEverything() const { return bRenderEverything; }

	/** Largest area seen by each camera: a position outside of all of them is never visible. */
	void GetHysteresisBoxes(TArray<FBox>& OutBoxes) const;

private:
	/** Render area of a player camera. */
	struct FCameraRenderBox
	{
		FBox Box = FBox(ForceInit);
		FBox HysteresisBox = FBox(ForceInit);
	};

	TArray<FCameraRenderBox> RenderBoxes;
	bool bRenderEverything = false;
};
