// Copyright (C) 2024 Van de Walle Bastien
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
// http://www.apache.org/licenses/LICENSE-2.0

#pragma once

#include "GameFramework/Actor.h"

#include "RecallGridActor.generated.h"

class ARecallGridCellActor;
class UChildActorComponent;

/**
 * An actor used to generate a grid that can be selected by a mouse or a controller.
 * The grid can be used to pass/receive input and display the selection.
 *
 * The cells are only used for the selection, the simulation uses FRecallGridDefinition. When the grid is resized, the
 * cells are kept instead of destroyed, and they are updated over several frames.
 *
 * The grid can be surrounded by a border of cells which repeat the coordinates of the opposite side, to select the
 * cells across the edges. The border is not included in the grid size, the cell count and the cell indices.
 */
UCLASS(Abstract, Blueprintable, DisplayName="RE Grid Actor")
class RECALLGRIDSELECTION_API ARecallGridActor : public AActor
{
	GENERATED_UCLASS_BODY()

public:
	FVector GetGridPosition(int32 CellIndex) const;
	int32 GetGridCellIndex(int32 PosX, int32 PosY) const;
	int32 GetGridCellIndexFromWorldPosition(const FVector& WorldPosition) const;
	int32 GetGridCenterCellIndex() const;
	
	int32 GetGridSizeX() const { return GridSizeX; }
	int32 GetGridSizeY() const { return GridSizeY; }
	int32 GetTotalCellCount() const { return GridSizeX * GridSizeY; }
	float GetGridCellSize() const { return CellSize; }
	
	int32 GetBorderSize() const { return BorderSize; }

	/**
	 * Finds a cell from its coordinates before wrapping: the border goes from -BorderSize to GridSize + BorderSize - 1.
	 * @return Null when the coordinates are outside of the border, or when the cell is not updated yet after a resize.
	 */
	ARecallGridCellActor* GetGridCell(int32 PosX, int32 PosY) const;

	/** @return The cell at this position, null in the same cases as GetGridCell. */
	ARecallGridCellActor* GetGridCellFromWorldPosition(const FVector& WorldPosition) const;

	/** @param NewBorderSize Width in cells of the border repeating the opposite side of the grid. */
	void SetGridSize(int32 NewGridSizeX, int32 NewGridSizeY, int32 NewBorderSize = 0);

	//~ Begin AActor Interface
public:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;
	//~ End AActor Interface
	
	//~ Begin AActor Interface
protected:
	virtual void BeginPlay() override;
	//~ End AActor Interface

protected:
	UPROPERTY(EditAnywhere, Category=Grid)
	TSubclassOf<ARecallGridCellActor> GridCellClass;
	
	UPROPERTY(EditAnywhere, Category=Grid, meta=(ClampMin=1))
	int32 GridSizeX = 24;
	
	UPROPERTY(EditAnywhere, Category=Grid, meta=(ClampMin=1))
	int32 GridSizeY = 16;
	
	UPROPERTY(EditAnywhere, Category=Grid, meta=(Units=Centimeters, ClampMin=0.0))
	float CellSize = 100.0f;

	/** Total number of cells to create when the game starts, so they don't have to be spawned when the grid grows. */
	UPROPERTY(EditAnywhere, Category=Grid, AdvancedDisplay, meta=(ClampMin=0))
	int32 PrespawnedCellCount = 0;

	/** Time spent each frame to update the cells after a resize. At least one cell is updated. */
	UPROPERTY(EditAnywhere, Category=Grid, AdvancedDisplay, meta=(Units=Milliseconds, ClampMin=0.0), DisplayName="Max Fill Time")
	float MaxFillTimeMs = 100.0f;

	/**
	 * Cells of the grid, then of its border (see GetCellPositionWithBorder). During the game, the array never shrinks: the cells after the grid
	 * are spare cells, disabled over time and reused when the grid grows.
	 */
	UPROPERTY()
	TArray<TObjectPtr<UChildActorComponent>> ChildActorComponents;

	/** Number of cells ready to use. The next ones are not updated yet since the last resize. */
	UPROPERTY(Transient)
	int32 FilledCellCount = 0;

	/** The cells from this index are disabled. */
	UPROPERTY(Transient)
	int32 EnabledCellCount = 0;

	UPROPERTY(Transient)
	int32 BorderSize = 0;

private:
	int32 GetCellCountWithBorder() const { return (GridSizeX + BorderSize * 2) * (GridSizeY + BorderSize * 2); }

	/** The grid cells are stored first, with the same indices as the grid. The border cells are stored after them. */
	FIntPoint GetCellPositionWithBorder(int32 Index) const;
	int32 GetCellIndexWithBorder(int32 PosX, int32 PosY) const;

	/** All the cells have to be filled again, since their coordinates depend on the grid size. */
	void ResetCells();

	/** Fills the cells of the grid, then disables the spare cells. @return True when everything is updated. */
	bool UpdateCells(float MaxTimeMs);
	void FillCell(int32 Index);

	UChildActorComponent* CreateCell(const FVector& RelativeLocation);
};
