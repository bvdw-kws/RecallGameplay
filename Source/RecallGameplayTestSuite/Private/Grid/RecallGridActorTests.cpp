// Copyright (C) 2024 Van de Walle Bastien
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
// http://www.apache.org/licenses/LICENSE-2.0

#include "RecallGridActorTestTypes.h"

#include "Async/TaskGraphInterfaces.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "System/Grid/RecallGridRegistry.h"
#include "System/Grid/RecallGridSelectionSubsystem.h"

ARecallGridTestCellActor::ARecallGridTestCellActor(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

ARecallGridTestHiddenCellActor::ARecallGridTestHiddenCellActor(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetHidden(true);
	SetActorEnableCollision(false);
}

ARecallGridTestActor::ARecallGridTestActor(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr float GridTestCellSize = 100.0f;
	const FVector GridTestLocation(1000.0, -500.0, 50.0);

	/** Game world with a single grid. Each test ticks the grid itself. */
	struct FGridTestWorld
	{
		UWorld* World = nullptr;
		ARecallGridTestActor* Grid = nullptr;

		explicit FGridTestWorld(const FIntPoint& GridSize, const int32 PrespawnedCellCount = 0,
			TSubclassOf<ARecallGridCellActor> CellClass = ARecallGridTestCellActor::StaticClass())
		{
			World = UWorld::CreateWorld(EWorldType::Game, false);
			GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
			World->SetBegunPlay(true);

			const FTransform Transform(GridTestLocation);
			Grid = World->SpawnActorDeferred<ARecallGridTestActor>(ARecallGridTestActor::StaticClass(), Transform);
			Grid->SetSettings(CellClass, GridSize, PrespawnedCellCount);
			Grid->FinishSpawning(Transform);
			Grid->SetMaxFillTimeMs(0.0f);
		}

		~FGridTestWorld()
		{
			World->EndPlay(EEndPlayReason::Destroyed);
			World->DestroyWorld(false);
			GEngine->DestroyWorldContext(World);
		}

		UE_NONCOPYABLE(FGridTestWorld);

		void Fill() const
		{
			while (!Grid->IsUpdated())
			{
				Grid->Tick(0.0f);
			}
		}

		TSet<const AActor*> GetAllCells() const
		{
			TSet<const AActor*> Cells;
			for (TActorIterator<ARecallGridTestCellActor> It(World); It; ++It)
			{
				Cells.Add(*It);
			}
			return Cells;
		}
	};

	/** Independent from the modulo of the grid actor. */
	int32 WrapTestCoordinate(int32 Value, const int32 Size)
	{
		while (Value < 0)
		{
			Value += Size;
		}
		while (Value >= Size)
		{
			Value -= Size;
		}
		return Value;
	}

	bool IsCellEnabled(const AActor& Cell)
	{
		return !Cell.IsHidden() && Cell.GetActorEnableCollision();
	}

	/** Checks all the cells of an updated grid, including its border and its spare cells. */
	void TestFilledGrid(FAutomationTestBase& Test, const FGridTestWorld& TestWorld, const FIntPoint& GridSize,
		const int32 BorderSize, const FString& Name)
	{
		const ARecallGridTestActor& Grid = *TestWorld.Grid;
		const int32 ExpectedCellCount = (GridSize.X + BorderSize * 2) * (GridSize.Y + BorderSize * 2);
		Test.TestEqual(Name + TEXT(": cell count"), Grid.GetCellCount(), ExpectedCellCount);
		Test.TestTrue(Name + TEXT(": spare cell count"), Grid.GetSpareCellCount() >= 0);
		Test.TestEqual(Name + TEXT(": filled cell count"), Grid.GetFilledCellCount(), ExpectedCellCount);

		TSet<const AActor*> UsedCells;
		int32 WrongCellCount = 0;
		for (int32 PosY = -BorderSize; PosY < GridSize.Y + BorderSize; ++PosY)
		{
			for (int32 PosX = -BorderSize; PosX < GridSize.X + BorderSize; ++PosX)
			{
				const ARecallGridTestCellActor* Cell = Grid.GetTestCell(PosX, PosY);
				const FVector ExpectedLocation = GridTestLocation
					+ FVector((PosX + 0.5) * GridTestCellSize, (PosY + 0.5) * GridTestCellSize, 0.0);
				const FIntVector ExpectedCoordinates(
					WrapTestCoordinate(PosX, GridSize.X), WrapTestCoordinate(PosY, GridSize.Y), 0);

				if (!Cell
					|| !Cell->GetActorLocation().Equals(ExpectedLocation, 0.01)
					|| Cell->GetCellCoordinates() != ExpectedCoordinates
					|| Grid.GetGridCellFromWorldPosition(ExpectedLocation) != Cell
					|| !FMath::IsNearlyEqual(Cell->GetBoxExtent().X, GridTestCellSize * 0.5)
					|| !FMath::IsNearlyEqual(Cell->GetBoxExtent().Y, GridTestCellSize * 0.5)
					|| !IsCellEnabled(*Cell))
				{
					++WrongCellCount;
					continue;
				}
				UsedCells.Add(Cell);
			}
		}
		Test.TestEqual(Name + TEXT(": wrong cells"), WrongCellCount, 0);
		Test.TestEqual(Name + TEXT(": unique cells"), UsedCells.Num(), ExpectedCellCount);

		for (const FIntPoint& Outside : { FIntPoint(-BorderSize - 1, 0), FIntPoint(GridSize.X + BorderSize, 0),
			FIntPoint(0, -BorderSize - 1), FIntPoint(0, GridSize.Y + BorderSize) })
		{
			const FVector Location = GridTestLocation
				+ FVector((Outside.X + 0.5) * GridTestCellSize, (Outside.Y + 0.5) * GridTestCellSize, 0.0);
			Test.TestNull(Name + TEXT(": cell outside of the border"), Grid.GetGridCell(Outside.X, Outside.Y));
			Test.TestNull(Name + TEXT(": position outside of the border"), Grid.GetGridCellFromWorldPosition(Location));
		}

		const TArray<TObjectPtr<UChildActorComponent>>& Components = Grid.GetCellComponents();
		for (int32 Index = ExpectedCellCount; Index < Components.Num(); ++Index)
		{
			UsedCells.Add(Components[Index] ? Components[Index]->GetChildActor() : nullptr);
		}
		Test.TestEqual(Name + TEXT(": spare cells not disabled"), Grid.GetEnabledSpareCellCount(), 0);
		Test.TestEqual(Name + TEXT(": all the cells are used once"), UsedCells.Num(), Components.Num());
		Test.TestEqual(Name + TEXT(": no lost cell"), TestWorld.GetAllCells().Num(), UsedCells.Num());
	}

	/** The simulation must not be affected by the border or by the cells which are not filled yet. */
	void TestGridDefinition(FAutomationTestBase& Test, const ARecallGridActor& Grid, const FIntPoint& GridSize,
		const FString& Name)
	{
		const FRecallGridDefinition Definition = FRecallGridDefinition::FromGridActor(Grid);
		Test.TestEqual(Name + TEXT(": definition size X"), Definition.GridSizeX, GridSize.X);
		Test.TestEqual(Name + TEXT(": definition size Y"), Definition.GridSizeY, GridSize.Y);
		Test.TestEqual(Name + TEXT(": total cell count"), Grid.GetTotalCellCount(), GridSize.X * GridSize.Y);
		Test.TestEqual(Name + TEXT(": index before the edge"), Grid.GetGridCellIndex(-1, 0), static_cast<int32>(INDEX_NONE));
		Test.TestEqual(Name + TEXT(": index after the edge"), Grid.GetGridCellIndex(GridSize.X, 0), static_cast<int32>(INDEX_NONE));

		int32 WrongCellCount = 0;
		for (int32 CellIndex = 0; CellIndex < GridSize.X * GridSize.Y; ++CellIndex)
		{
			const FVector Position = Grid.GetGridPosition(CellIndex);
			if (Grid.GetGridCellIndex(CellIndex % GridSize.X, CellIndex / GridSize.X) != CellIndex
				|| !Position.Equals(Definition.GetGridPosition(CellIndex), 0.01)
				|| Grid.GetGridCellIndexFromWorldPosition(Position) != CellIndex)
			{
				++WrongCellCount;
			}
		}
		Test.TestEqual(Name + TEXT(": wrong indices or positions"), WrongCellCount, 0);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRecallGridActorPoolTest, "Recall.GridActor.Spare.ReusesSpareCells",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRecallGridActorPoolTest::RunTest(const FString& Parameters)
{
	const FGridTestWorld TestWorld(FIntPoint(6, 5));
	ARecallGridTestActor& Grid = *TestWorld.Grid;
	TestFilledGrid(*this, TestWorld, FIntPoint(6, 5), 0, TEXT("Initial"));
	const TSet<const AActor*> InitialCells = TestWorld.GetAllCells();

	Grid.SetGridSize(3, 4);
	TestEqual(TEXT("The extra cells become spare cells"), Grid.GetSpareCellCount(), 18);
	TestEqual(TEXT("The spare cells are disabled over time"), Grid.GetEnabledSpareCellCount(), 18);
	TestTrue(TEXT("The grid ticks to disable them"), Grid.IsActorTickEnabled());
	TestWorld.Fill();
	TestFilledGrid(*this, TestWorld, FIntPoint(3, 4), 0, TEXT("Shrink"));
	TestEqual(TEXT("No cell is destroyed"), TestWorld.GetAllCells().Intersect(InitialCells).Num(), 30);

	Grid.SetGridSize(5, 6);
	TestWorld.Fill();
	TestFilledGrid(*this, TestWorld, FIntPoint(5, 6), 0, TEXT("Same cell count as before"));
	TestEqual(TEXT("No cell is spawned"), TestWorld.GetAllCells().Difference(InitialCells).Num(), 0);
	TestEqual(TEXT("No spare cell"), Grid.GetSpareCellCount(), 0);

	Grid.SetGridSize(8, 5);
	TestWorld.Fill();
	TestFilledGrid(*this, TestWorld, FIntPoint(8, 5), 0, TEXT("Grow"));
	TestEqual(TEXT("All the cells are reused"), TestWorld.GetAllCells().Intersect(InitialCells).Num(), 30);
	TestEqual(TEXT("Only the missing cells are spawned"), TestWorld.GetAllCells().Num(), 40);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRecallGridActorHiddenPoolTest, "Recall.GridActor.Spare.KeepsDefaultVisibilityAndCollision",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRecallGridActorHiddenPoolTest::RunTest(const FString& Parameters)
{
	const FGridTestWorld TestWorld(FIntPoint(3, 3), 0, ARecallGridTestHiddenCellActor::StaticClass());
	TestWorld.Grid->SetGridSize(1, 1);
	TestWorld.Fill();
	TestWorld.Grid->SetGridSize(3, 3);
	TestWorld.Fill();

	for (const AActor* Cell : TestWorld.GetAllCells())
	{
		TestTrue(TEXT("The reused cell is still hidden"), Cell->IsHidden());
		TestFalse(TEXT("The reused cell still has no collision"), Cell->GetActorEnableCollision());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRecallGridActorPrespawnTest, "Recall.GridActor.Spare.PrespawnsCells",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRecallGridActorPrespawnTest::RunTest(const FString& Parameters)
{
	const FGridTestWorld TestWorld(FIntPoint(3, 3), 64);
	TestFilledGrid(*this, TestWorld, FIntPoint(3, 3), 0, TEXT("Initial"));
	TestEqual(TEXT("The other cells are spare cells"), TestWorld.Grid->GetSpareCellCount(), 55);
	const TSet<const AActor*> InitialCells = TestWorld.GetAllCells();

	TestWorld.Grid->SetGridSize(4, 4, 2);
	TestWorld.Fill();
	TestFilledGrid(*this, TestWorld, FIntPoint(4, 4), 2, TEXT("Grow"));
	TestEqual(TEXT("No cell is spawned"), TestWorld.GetAllCells().Difference(InitialCells).Num(), 0);
	TestEqual(TEXT("No spare cell"), TestWorld.Grid->GetSpareCellCount(), 0);

	// The grid can already be larger than the setting.
	const FGridTestWorld LargeTestWorld(FIntPoint(3, 3), 4);
	TestFilledGrid(*this, LargeTestWorld, FIntPoint(3, 3), 0, TEXT("Larger than the setting"));
	TestEqual(TEXT("No spare cell is created"), LargeTestWorld.Grid->GetSpareCellCount(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRecallGridActorFillTest, "Recall.GridActor.Fill.UpdatesCellsOverTime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRecallGridActorFillTest::RunTest(const FString& Parameters)
{
	const FGridTestWorld TestWorld(FIntPoint(2, 2));
	ARecallGridTestActor& Grid = *TestWorld.Grid;
	TestFalse(TEXT("The grid does not tick once filled"), Grid.IsActorTickEnabled());

	Grid.SetGridSize(2, 2);
	TestTrue(TEXT("The same size does not update the cells"), Grid.IsUpdated() && !Grid.IsActorTickEnabled());
	Grid.SetGridSize(0, -1, -1);
	TestWorld.Fill();
	TestFilledGrid(*this, TestWorld, FIntPoint(1, 1), 0, TEXT("Clamped"));
	Grid.SetGridSize(0, 0);
	TestTrue(TEXT("The same clamped size does not update the cells"), Grid.IsUpdated());

	constexpr int32 SizeX = 4;
	constexpr int32 SizeY = 3;
	Grid.SetGridSize(SizeX, SizeY);
	TestGridDefinition(*this, Grid, FIntPoint(SizeX, SizeY), TEXT("While filling"));

	for (int32 FilledCount = 0; FilledCount <= SizeX * SizeY; ++FilledCount)
	{
		TestEqual(TEXT("One cell is filled per tick"), Grid.GetFilledCellCount(), FilledCount);
		for (int32 Index = 0; Index < SizeX * SizeY; ++Index)
		{
			// The first cell is kept from the previous size, but it is not updated yet.
			TestEqual(FString::Printf(TEXT("Cell %d is available with %d filled cells"), Index, FilledCount),
				Grid.GetGridCell(Index % SizeX, Index / SizeX) != nullptr, Index < FilledCount);
		}

		const bool bFilled = FilledCount == SizeX * SizeY;
		TestEqual(TEXT("The grid only ticks while there are cells to fill"), Grid.IsActorTickEnabled(), !bFilled);
		if (!bFilled)
		{
			Grid.Tick(0.0f);
		}
	}
	TestFilledGrid(*this, TestWorld, FIntPoint(SizeX, SizeY), 0, TEXT("Filled"));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRecallGridActorInterruptedFillTest, "Recall.GridActor.Fill.CanBeInterrupted",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRecallGridActorInterruptedFillTest::RunTest(const FString& Parameters)
{
	struct FResize
	{
		FIntPoint GridSize;
		int32 BorderSize;
	};
	const FResize Resizes[] = { { { 9, 7 }, 2 }, { { 4, 3 }, 1 }, { { 12, 2 }, 0 }, { { 3, 8 }, 3 }, { { 2, 2 }, 0 } };

	// Interrupt each resize after a different number of ticks.
	for (const int32 TickCount : { 0, 1, 7, 20 })
	{
		const FGridTestWorld TestWorld(FIntPoint(5, 4));
		for (const FResize& Resize : Resizes)
		{
			TestWorld.Grid->SetGridSize(Resize.GridSize.X, Resize.GridSize.Y, Resize.BorderSize);
			for (int32 Tick = 0; Tick < TickCount; ++Tick)
			{
				TestWorld.Grid->Tick(0.0f);
			}
		}

		TestWorld.Grid->SetGridSize(6, 5, 1);
		TestWorld.Fill();
		TestFilledGrid(*this, TestWorld, FIntPoint(6, 5), 1, FString::Printf(TEXT("Interrupted after %d ticks"), TickCount));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRecallGridActorBorderTest, "Recall.GridActor.Border.RepeatsOppositeSide",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRecallGridActorBorderTest::RunTest(const FString& Parameters)
{
	const FGridTestWorld TestWorld(FIntPoint(14, 9));
	ARecallGridTestActor& Grid = *TestWorld.Grid;

	for (const FIntPoint& GridSize : { FIntPoint(14, 9), FIntPoint(9, 14), FIntPoint(9, 8), FIntPoint(3, 2) })
	{
		// The border can be larger than the grid.
		for (const int32 BorderSize : { 5, 6, 0 })
		{
			const FString Name = FString::Printf(TEXT("%dx%d, border %d"), GridSize.X, GridSize.Y, BorderSize);
			Grid.SetGridSize(GridSize.X, GridSize.Y, BorderSize);
			TestWorld.Fill();
			TestFilledGrid(*this, TestWorld, GridSize, BorderSize, Name);
			TestGridDefinition(*this, Grid, GridSize, Name);
		}
	}

	// Adding a border does not move the grid cells, and they are filled first.
	Grid.SetGridSize(14, 9, 0);
	TestWorld.Fill();
	TMap<FIntPoint, const ARecallGridTestCellActor*> GridCells;
	for (int32 PosY = 0; PosY < 9; ++PosY)
	{
		for (int32 PosX = 0; PosX < 14; ++PosX)
		{
			GridCells.Add(FIntPoint(PosX, PosY), Grid.GetTestCell(PosX, PosY));
		}
	}
	for (const int32 BorderSize : { 5, 6, 0 })
	{
		Grid.SetGridSize(14, 9, BorderSize);
		for (int32 Tick = 0; Tick < 14 * 9; ++Tick)
		{
			Grid.Tick(0.0f);
		}

		int32 MovedCellCount = 0;
		for (const TPair<FIntPoint, const ARecallGridTestCellActor*>& GridCell : GridCells)
		{
			MovedCellCount += Grid.GetTestCell(GridCell.Key.X, GridCell.Key.Y) != GridCell.Value ? 1 : 0;
		}
		TestEqual(FString::Printf(TEXT("Grid cells moved by a border of %d"), BorderSize), MovedCellCount, 0);
		TestWorld.Fill();
	}

	// Explicit example: each side and each corner.
	Grid.SetGridSize(14, 9, 5);
	TestWorld.Fill();
	struct FBorderExample
	{
		FIntPoint Position;
		FIntVector Coordinates;
	};
	const FBorderExample Examples[] = {
		{ { -1, 3 }, { 13, 3, 0 } }, { { -5, 3 }, { 9, 3, 0 } }, { { 14, 3 }, { 0, 3, 0 } }, { { 18, 3 }, { 4, 3, 0 } },
		{ { 2, -1 }, { 2, 8, 0 } }, { { 2, 13 }, { 2, 4, 0 } },
		{ { -1, -1 }, { 13, 8, 0 } }, { { 14, 9 }, { 0, 0, 0 } }, { { -5, 13 }, { 9, 4, 0 } }, { { 18, -5 }, { 4, 4, 0 } } };
	for (const FBorderExample& Example : Examples)
	{
		ARecallGridTestCellActor* Cell = Grid.GetTestCell(Example.Position.X, Example.Position.Y);
		if (TestNotNull(TEXT("Border cell"), Cell))
		{
			TestEqual(FString::Printf(TEXT("Coordinates of %s"), *Example.Position.ToString()),
				Cell->GetCellCoordinates(), Example.Coordinates);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRecallGridActorSubsystemBorderTest, "Recall.GridActor.Border.DoesNotChangeSimulationGrid",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRecallGridActorSubsystemBorderTest::RunTest(const FString& Parameters)
{
	const FGridTestWorld TestWorld(FIntPoint(4, 4));
	URecallGridSelectionSubsystem* GridSystem = UWorld::GetSubsystem<URecallGridSelectionSubsystem>(TestWorld.World);
	if (!TestNotNull(TEXT("Grid subsystem"), GridSystem))
	{
		return false;
	}

	TestTrue(TEXT("The grid is resized"), GridSystem->SetGridSize(7, 6, NAME_None, 5));

	// The actor is resized by a game thread task.
	FTaskGraphInterface::Get().ProcessThreadUntilIdle(ENamedThreads::GameThread);
	TestEqual(TEXT("The actor has a border"), TestWorld.Grid->GetBorderSize(), 5);
	TestWorld.Fill();
	TestFilledGrid(*this, TestWorld, FIntPoint(7, 6), 5, TEXT("Subsystem"));

	TestEqual(TEXT("Simulation size X"), GridSystem->GetGridSizeX(), 7);
	TestEqual(TEXT("Simulation size Y"), GridSystem->GetGridSizeY(), 6);
	TestEqual(TEXT("Simulation origin"), GridSystem->GetGridOrigin(), GridTestLocation);
	TestEqual(TEXT("First cell"), GridSystem->GetGridCellIndex(FIntVector::ZeroValue), 0);
	TestEqual(TEXT("Last cell"), GridSystem->GetGridCellIndex(FIntVector(6, 5, 0)), 41);

	// Every border cell must select a valid cell.
	for (int32 PosY = -5; PosY < 11; ++PosY)
	{
		for (int32 PosX = -5; PosX < 12; ++PosX)
		{
			const ARecallGridTestCellActor* Cell = TestWorld.Grid->GetTestCell(PosX, PosY);
			TestTrue(TEXT("The coordinates are valid for the simulation"),
				Cell && GridSystem->GetGridCellIndex(Cell->GetCellCoordinates()) != INDEX_NONE);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRecallGridSubsystemShrinkTest, "Recall.GridActor.Shrink.RemovedCellsAreNotEmpty",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRecallGridSubsystemShrinkTest::RunTest(const FString& Parameters)
{
	const FGridTestWorld TestWorld(FIntPoint(4, 4));
	URecallGridSelectionSubsystem* GridSystem = UWorld::GetSubsystem<URecallGridSelectionSubsystem>(TestWorld.World);
	if (!TestNotNull(TEXT("Grid subsystem"), GridSystem))
	{
		return false;
	}

	TestTrue(TEXT("The last cell is empty"), GridSystem->IsEmptyCell(15));
	TestTrue(TEXT("The grid is resized"), GridSystem->SetGridSize(3, 3));
	TestTrue(TEXT("The new last cell is empty"), GridSystem->IsEmptyCell(8));
	TestFalse(TEXT("Nothing can be placed on a removed cell"), GridSystem->IsEmptyCell(15));

	// The actor is resized by a game thread task.
	FTaskGraphInterface::Get().ProcessThreadUntilIdle(ENamedThreads::GameThread);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRecallGridActorHoverTest, "Recall.GridActor.Hover.SelectsCells",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRecallGridActorHoverTest::RunTest(const FString& Parameters)
{
	const FGridTestWorld TestWorld(FIntPoint(6, 6));
	ARecallGridTestActor& Grid = *TestWorld.Grid;

	const auto TestInputs = [this](ARecallGridTestCellActor& Cell,
		const TArray<FRecallGridTestInput>& ExpectedInputs, const TCHAR* Name)
	{
		TestTrue(Name, Cell.SentInputs == ExpectedInputs);
		Cell.SentInputs.Reset();
	};
	constexpr ERecallGridSelectionInputType Select = ERecallGridSelectionInputType::Select;
	constexpr ERecallGridSelectionInputType Deselect = ERecallGridSelectionInputType::Deselect;

	Grid.SetGridSize(6, 6, 2);
	TestWorld.Fill();
	ARecallGridTestCellActor* InnerCell = Grid.GetTestCell(1, 2);
	ARecallGridTestCellActor* BorderCell = Grid.GetTestCell(-1, 7);
	ARecallGridTestCellActor* LastCell = Grid.GetTestCell(7, 7);
	if (!TestNotNull(TEXT("Inner cell"), InnerCell) || !TestNotNull(TEXT("Border cell"), BorderCell)
		|| !TestNotNull(TEXT("Last cell"), LastCell))
	{
		return false;
	}

	InnerCell->BeginHover();
	InnerCell->EndHover();
	TestInputs(*InnerCell, { { Select, { 1, 2, 0 } }, { Deselect, { 1, 2, 0 } } }, TEXT("Inner cell"));
	BorderCell->BeginHover();
	BorderCell->EndHover();
	TestInputs(*BorderCell, { { Select, { 5, 1, 0 } }, { Deselect, { 5, 1, 0 } } }, TEXT("Border cell"));

	// Change the size while the cursor is over the cells. The last cell becomes a spare cell.
	InnerCell->BeginHover();
	LastCell->BeginHover();
	TestInputs(*LastCell, { { Select, { 1, 1, 0 } } }, TEXT("Corner cell"));
	Grid.SetGridSize(7, 7, 1);

	// Not updated yet: this cell is still at (-1, 7), which is in the border of the new grid.
	BorderCell->BeginHover();
	BorderCell->EndHover();
	TestInputs(*BorderCell, {}, TEXT("The cell which is not updated yet does not select anything"));

	TestWorld.Fill();
	TestNotEqual(TEXT("The inner cell has moved"), InnerCell->GetCellCoordinates(), FIntVector(1, 2, 0));
	InnerCell->EndHover();
	TestInputs(*InnerCell, { { Select, { 1, 2, 0 } }, { Deselect, { 1, 2, 0 } } },
		TEXT("The moved cell deselects the coordinates it has selected"));
	LastCell->EndHover();
	TestInputs(*LastCell, { { Deselect, { 1, 1, 0 } } },
		TEXT("The spare cell deselects the coordinates it has selected"));

	// Only fill the new grid: the spare cells are not disabled yet.
	Grid.SetGridSize(2, 2);
	for (int32 Tick = 0; Tick < 4; ++Tick)
	{
		Grid.Tick(0.0f);
	}
	TestEqual(TEXT("The new grid is filled"), Grid.GetFilledCellCount(), 4);
	TestTrue(TEXT("The spare cells are not disabled yet"), Grid.GetEnabledSpareCellCount() > 0);

	// The cell (0, 1) of the 7x7 grid is a spare cell, still over the cell (0, 1) of the new grid.
	const TArray<TObjectPtr<UChildActorComponent>>& Components = Grid.GetCellComponents();
	ARecallGridTestCellActor* InsideSpareCell = Cast<ARecallGridTestCellActor>(Components[7]->GetChildActor());
	ARecallGridTestCellActor* OutsideSpareCell = Cast<ARecallGridTestCellActor>(Components[20]->GetChildActor());
	if (TestNotNull(TEXT("Spare cell inside of the grid"), InsideSpareCell)
		&& TestNotNull(TEXT("Spare cell outside of the grid"), OutsideSpareCell))
	{
		InsideSpareCell->BeginHover();
		InsideSpareCell->EndHover();
		TestInputs(*InsideSpareCell, {}, TEXT("The spare cell inside of the grid is ignored"));
		OutsideSpareCell->BeginHover();
		OutsideSpareCell->EndHover();
		TestInputs(*OutsideSpareCell, {}, TEXT("The spare cell outside of the grid is ignored"));
	}

	if (ARecallGridTestCellActor* NewCell = Grid.GetTestCell(0, 1); TestNotNull(TEXT("New cell"), NewCell))
	{
		NewCell->BeginHover();
		NewCell->EndHover();
		TestInputs(*NewCell, { { Select, { 0, 1, 0 } }, { Deselect, { 0, 1, 0 } } }, TEXT("New cell"));
	}
	return true;
}

/** Resizes between a small grid and a large grid with a border, as a game with many players would. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRecallGridActorPerformanceTest, "Recall.GridActor.Performance.ResizeDoesNotFreeze",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRecallGridActorPerformanceTest::RunTest(const FString& Parameters)
{
	// A tick stops after the fill time, only the last cell can exceed it
	const double MaxDurationMs = GetDefault<ARecallGridTestActor>()->GetMaxFillTimeMs() + 5.0;
	constexpr int32 BorderSize = 6;
	constexpr int32 MaxCellCount = (70 + BorderSize * 2) * (70 + BorderSize * 2);

	for (const int32 PrespawnedCellCount : { 0, MaxCellCount })
	{
		const FGridTestWorld TestWorld(FIntPoint(14, 14), PrespawnedCellCount);
		ARecallGridTestActor& Grid = *TestWorld.Grid;
		Grid.SetMaxFillTimeMs(GetDefault<ARecallGridTestActor>()->GetMaxFillTimeMs());

		for (const int32 GridSize : { 70, 63, 14, 70 })
		{
			double StartTime = FPlatformTime::Seconds();
			Grid.SetGridSize(GridSize, GridSize, BorderSize);
			const double ResizeMs = (FPlatformTime::Seconds() - StartTime) * 1000.0;

			double SlowestTickMs = 0.0;
			double TotalTickMs = 0.0;
			int32 TickCount = 0;
			while (!Grid.IsUpdated())
			{
				StartTime = FPlatformTime::Seconds();
				Grid.Tick(0.0f);
				const double TickMs = (FPlatformTime::Seconds() - StartTime) * 1000.0;
				SlowestTickMs = FMath::Max(SlowestTickMs, TickMs);
				TotalTickMs += TickMs;
				++TickCount;
			}

			const FString Result = FString::Printf(
				TEXT("[%d prespawned cells, resize to %dx%d] resize %.2f ms, slowest tick %.2f ms, %d ticks, %.2f ms in total"),
				PrespawnedCellCount, GridSize, GridSize, ResizeMs, SlowestTickMs, TickCount, TotalTickMs);
			AddInfo(Result);
			TestTrue(FString::Printf(TEXT("%s, the limit is %.2f ms"), *Result, MaxDurationMs),
				ResizeMs <= MaxDurationMs && SlowestTickMs <= MaxDurationMs);
		}
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
