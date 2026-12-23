// Copyright (C) 2024 Van de Walle Bastien
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
// http://www.apache.org/licenses/LICENSE-2.0


#include "Utility/Representation/RecallRenderFilterUtils.h"

#include "Simulation/Player/Camera/RecallPlayerCameraTypes.h"

void FRecallCameraRenderFilter::AddCamera(const FVector& CameraPosition, const FRecallPlayerCameraSettings& Settings,
	const float RenderBoxScale/* = 1.0f */)
{
	if (Settings.RenderFilter == ERecallCameraRenderFilter::Off)
	{
		bRenderEverything = true;
		return;
	}

	const FVector Extent = Settings.RenderBoxExtent * RenderBoxScale;
	const FVector HysteresisExtent = Extent + FVector(Settings.RenderBoxHysteresis);

	FCameraRenderBox& RenderBox = RenderBoxes.AddDefaulted_GetRef();
	RenderBox.Box = FBox(CameraPosition - Extent, CameraPosition + Extent);
	RenderBox.HysteresisBox = FBox(CameraPosition - HysteresisExtent, CameraPosition + HysteresisExtent);
}

void FRecallCameraRenderFilter::Reset()
{
	RenderBoxes.Reset();
	bRenderEverything = false;
}

bool FRecallCameraRenderFilter::IsVisible(const FVector& Position, const bool bWasVisible) const
{
	if (bRenderEverything)
	{
		return true;
	}

	for (const FCameraRenderBox& RenderBox : RenderBoxes)
	{
		if ((bWasVisible ? RenderBox.HysteresisBox : RenderBox.Box).IsInside(Position))
		{
			return true;
		}
	}

	return false;
}

void FRecallCameraRenderFilter::GetHysteresisBoxes(TArray<FBox>& OutBoxes) const
{
	OutBoxes.Reset(RenderBoxes.Num());
	for (const FCameraRenderBox& RenderBox : RenderBoxes)
	{
		OutBoxes.Add(RenderBox.HysteresisBox);
	}
}
