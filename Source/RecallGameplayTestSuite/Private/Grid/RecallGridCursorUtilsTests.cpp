// Copyright (C) 2024 Van de Walle Bastien
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
// http://www.apache.org/licenses/LICENSE-2.0

#include "Misc/AutomationTest.h"
#include "Utility/Grid/RecallGridCursorUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRecallGridCursorPositionTest, "Recall.GridCursor.Position",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRecallGridCursorPositionTest::RunTest(const FString& Parameters)
{
	using namespace Recall::GridSelection::Utils;

	const FVector SelectionPosition(100.0, 200.0, 10.0);
	const FVector PointerPosition(150.0, 250.0, 75.0);

	// Without the pointer: on the selected cell.
	TestEqual(TEXT("Selected cell"), GetCursorPosition(SelectionPosition, false, PointerPosition, 0), SelectionPosition);

	// With the pointer: under the pointer, on the plane of the selection.
	TestEqual(TEXT("Pointer"), GetCursorPosition(SelectionPosition, true, PointerPosition, 0), FVector(150.0, 250.0, 10.0));

	// Each cursor is a little higher than the previous one.
	TestEqual(TEXT("Third cursor on the selected cell"), GetCursorPosition(SelectionPosition, false, PointerPosition, 2),
		SelectionPosition + FVector(0.0, 0.0, 2.0 * CursorZOffset));
	TestEqual(TEXT("Second cursor under the pointer"), GetCursorPosition(SelectionPosition, true, PointerPosition, 1),
		FVector(150.0, 250.0, 10.0 + CursorZOffset));

	// Even with 100 players the cursors stay on the plane of the selection, so they are drawn under the pointer.
	const double LastCursorHeight = GetCursorPosition(SelectionPosition, true, PointerPosition, 99).Z - SelectionPosition.Z;
	TestTrue(TEXT("100 cursors stay within 1uu of the plane"), LastCursorHeight > 0.0 && LastCursorHeight <= 1.0);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
