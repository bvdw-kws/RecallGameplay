// Copyright (C) 2024 Van de Walle Bastien
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
// http://www.apache.org/licenses/LICENSE-2.0

#include "Misc/AutomationTest.h"
#include "System/Grid/RecallGridRegistry.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRecallGridRegistryReservedCellTest, "Recall.Grid.Registry.ReservedCell",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRecallGridRegistryReservedCellTest::RunTest(const FString& Parameters)
{
	constexpr int32 CellIndex = 4;
	const FMassEntityHandle Entity(1, 1);

	FRecallGridRegistry Registry;
	TestTrue(TEXT("The cell starts empty"), Registry.IsEmptyCell(CellIndex));

	const int32 ReservationNumber = Registry.ReserveCell(CellIndex);
	TestFalse(TEXT("A reserved cell can't be used by another entity"), Registry.IsEmptyCell(CellIndex));
	TestFalse(TEXT("A reserved cell has no entity yet"), Registry.GetCellEntity(CellIndex).IsSet());

	Registry.RegisterCell(CellIndex, Entity);
	TestTrue(TEXT("The entity uses the reserved cell"), Registry.GetCellEntity(CellIndex) == Entity);
	TestEqual(TEXT("The reservation is kept"), Registry.GetCellReservationNumber(CellIndex), ReservationNumber);

	Registry.UnregisterCell(CellIndex);
	TestTrue(TEXT("The cell is empty again"), Registry.IsEmpty());
	TestNotEqual(TEXT("Another reservation has another number"), Registry.ReserveCell(CellIndex), ReservationNumber);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
