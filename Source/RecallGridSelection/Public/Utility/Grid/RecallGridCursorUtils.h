// Copyright (C) 2024 Van de Walle Bastien
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
// http://www.apache.org/licenses/LICENSE-2.0

#pragma once

#include "CoreMinimal.h"

namespace Recall::GridSelection::Utils
{
	/**
	 * Height between two cursors, to avoid Z fighting between them.
	 * Kept tiny: the pointer is projected on the floor, so a raised cursor is drawn away from the pointer by perspective
	 * (with 100 players, a 1.0 step raised the last cursors ~100uu and visibly offset them).
	 */
	constexpr double CursorZOffset = 0.01;

	/**
	 * Position of a cursor entity: the cell selected by its owner, or the pointer of its owner kept on the plane of the
	 * selection. The pointer world position was projected by the owning player with its own camera, so it is the same
	 * on every peer.
	 * @param CursorIndex Each cursor is raised by CursorZOffset more than the previous one.
	 */
	inline FVector GetCursorPosition(const FVector& SelectionPosition, const bool bUsePointerPosition,
		const FVector& PointerWorldPosition, const int32 CursorIndex)
	{
		FVector Position = bUsePointerPosition
			? FVector(PointerWorldPosition.X, PointerWorldPosition.Y, SelectionPosition.Z)
			: SelectionPosition;
		Position.Z += CursorIndex * CursorZOffset;
		return Position;
	}
} // namespace Recall::GridSelection::Utils
