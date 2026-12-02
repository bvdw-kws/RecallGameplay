// Copyright (C) 2024 Van de Walle Bastien
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
// http://www.apache.org/licenses/LICENSE-2.0

#include "Misc/AutomationTest.h"
#include "System/Grid/RecallGridRegistry.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRecallGridDefinitionWrappedCellIndexTest, "Recall.GridDefinition.WrappedCellIndex",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRecallGridDefinitionWrappedCellIndexTest::RunTest(const FString& Parameters)
{
	FRecallGridDefinition Definition;
	Definition.GridSizeX = 5;
	Definition.GridSizeY = 4;
	Definition.CellSize = 100.0f;

	const auto Index = [&Definition](int32 X, int32 Y) { return Definition.GridSizeX * Y + X; };

	// Inside of the grid: same as without wrapping.
	TestEqual(TEXT("Inside cell"), Definition.GetWrappedGridCellIndex(2, 3), Index(2, 3));
	TestEqual(TEXT("Inside cell without wrapping"), Definition.GetGridCellIndex(2, 3), Index(2, 3));

	// Past one edge: the opposite side.
	TestEqual(TEXT("Left of X=0"), Definition.GetWrappedGridCellIndex(-1, 1), Index(4, 1));
	TestEqual(TEXT("Right of the last X"), Definition.GetWrappedGridCellIndex(5, 1), Index(0, 1));
	TestEqual(TEXT("Below Y=0"), Definition.GetWrappedGridCellIndex(2, -1), Index(2, 3));
	TestEqual(TEXT("Above the last Y"), Definition.GetWrappedGridCellIndex(2, 4), Index(2, 0));
	TestEqual(TEXT("Corner"), Definition.GetWrappedGridCellIndex(-1, -1), Index(4, 3));

	// Offsets larger than the grid.
	TestEqual(TEXT("Several grids to the left"), Definition.GetWrappedGridCellIndex(-11, 0), Index(4, 0));
	TestEqual(TEXT("Several grids up"), Definition.GetWrappedGridCellIndex(1, 9), Index(1, 1));

	// Without wrapping the cells outside of the grid do not exist.
	TestEqual(TEXT("Left of X=0 without wrapping"), Definition.GetGridCellIndex(-1, 1), static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("Above the last Y without wrapping"), Definition.GetGridCellIndex(2, 4), static_cast<int32>(INDEX_NONE));

	// An empty grid has no cell.
	const FRecallGridDefinition EmptyDefinition;
	TestEqual(TEXT("Empty grid"), EmptyDefinition.GetWrappedGridCellIndex(0, 0), static_cast<int32>(INDEX_NONE));

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
