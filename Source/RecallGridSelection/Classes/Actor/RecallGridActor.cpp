// Copyright (C) 2024 Van de Walle Bastien
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
// http://www.apache.org/licenses/LICENSE-2.0


#include "RecallGridActor.h"

#include "Components/ChildActorComponent.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "RecallGridCellActor.h"
#include "System/Grid/RecallGridSelectionSubsystem.h"

namespace
{
	constexpr float UnlimitedFillTimeMs = TNumericLimits<float>::Max();

	/** Also supports the negative values, and the borders larger than the grid. */
	int32 WrapCellCoordinate(const int32 Value, const int32 Size)
	{
		const int32 Remainder = Value % Size;
		return Remainder < 0 ? Remainder + Size : Remainder;
	}

	void SetCellEnabled(const UChildActorComponent& Component, const bool bEnabled)
	{
		if (AActor* ChildActor = Component.GetChildActor())
		{
			// Cells can be hidden or without collision by default.
			const AActor* DefaultActor = ChildActor->GetClass()->GetDefaultObject<AActor>();
			ChildActor->SetActorHiddenInGame(!bEnabled || DefaultActor->IsHidden());
			ChildActor->SetActorEnableCollision(bEnabled && DefaultActor->GetActorEnableCollision());
		}
	}
}

ARecallGridActor::ARecallGridActor(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	RootComponent = ObjectInitializer.CreateDefaultSubobject<USceneComponent>(this, TEXT("RootComponent"));

	// Only ticks while there are cells to fill.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
}

void ARecallGridActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	ResetCells();
	UpdateCells(UnlimitedFillTimeMs);
}

void ARecallGridActor::BeginPlay()
{
	Super::BeginPlay();

	// The cells may have been loaded with the level.
	ResetCells();
	UpdateCells(UnlimitedFillTimeMs);

	// Spare cells, after the cells of the grid.
	while (ChildActorComponents.Num() < PrespawnedCellCount)
	{
		UChildActorComponent* Component = CreateCell(FVector::ZeroVector);
		SetCellEnabled(*Component, false);
		ChildActorComponents.Add(Component);
	}

	if (auto* GridSelectionSystem = UWorld::GetSubsystem<URecallGridSelectionSubsystem>(GetWorld()))
	{
		GridSelectionSystem->RegisterGridActor(this);
	}
}

void ARecallGridActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (UpdateCells(MaxFillTimeMs))
	{
		SetActorTickEnabled(false);
	}
}

void ARecallGridActor::SetGridSize(int32 NewGridSizeX, int32 NewGridSizeY, int32 NewBorderSize)
{
	NewGridSizeX = FMath::Max(1, NewGridSizeX);
	NewGridSizeY = FMath::Max(1, NewGridSizeY);
	NewBorderSize = FMath::Max(0, NewBorderSize);

	if (GridSizeX == NewGridSizeX && GridSizeY == NewGridSizeY && BorderSize == NewBorderSize)
	{
		return;
	}

	GridSizeX = NewGridSizeX;
	GridSizeY = NewGridSizeY;
	BorderSize = NewBorderSize;

	ResetCells();

	if (HasActorBegunPlay())
	{
		SetActorTickEnabled(true);
	}
	else
	{
		UpdateCells(UnlimitedFillTimeMs);
	}
}

void ARecallGridActor::ResetCells()
{
	// The spare cells are only kept during the game, they must not be saved in the level.
	if (!HasActorBegunPlay())
	{
		const int32 CellCount = GetCellCountWithBorder();
		for (int32 Index = CellCount; Index < ChildActorComponents.Num(); ++Index)
		{
			if (IsValid(ChildActorComponents[Index]))
			{
				ChildActorComponents[Index]->DestroyComponent();
			}
		}

		ChildActorComponents.SetNum(FMath::Min(CellCount, ChildActorComponents.Num()));
		EnabledCellCount = FMath::Min(EnabledCellCount, ChildActorComponents.Num());
	}

	FilledCellCount = 0;
}

bool ARecallGridActor::UpdateCells(float MaxTimeMs)
{
	const double EndTime = FPlatformTime::Seconds() + MaxTimeMs * 0.001;
	const int32 CellCount = GetCellCountWithBorder();

	while (FilledCellCount < CellCount || EnabledCellCount > CellCount)
	{
		if (FilledCellCount < CellCount)
		{
			FillCell(FilledCellCount);
			++FilledCellCount;
			EnabledCellCount = FMath::Max(EnabledCellCount, FilledCellCount);
		}
		else
		{
			--EnabledCellCount;
			if (IsValid(ChildActorComponents[EnabledCellCount]))
			{
				SetCellEnabled(*ChildActorComponents[EnabledCellCount], false);
			}
		}

		if (FPlatformTime::Seconds() >= EndTime)
		{
			break;
		}
	}

	return FilledCellCount >= CellCount && EnabledCellCount <= CellCount;
}

void ARecallGridActor::FillCell(int32 Index)
{
	const FIntPoint Position = GetCellPositionWithBorder(Index);
	const FVector RelativeLocation((Position.X + 0.5f) * CellSize, (Position.Y + 0.5f) * CellSize, 0.f);

	if (Index >= ChildActorComponents.Num())
	{
		ChildActorComponents.Add(nullptr);
	}

	TObjectPtr<UChildActorComponent>& Component = ChildActorComponents[Index];
	if (!IsValid(Component))
	{
		Component = CreateCell(RelativeLocation);
	}
	else
	{
		Component->SetRelativeLocation(RelativeLocation);

		// Spare cell, or cell loaded with the level.
		if (Index >= EnabledCellCount)
		{
			SetCellEnabled(*Component, true);
		}
	}

	if (Component->GetChildActorClass() != GridCellClass)
	{
		Component->SetChildActorClass(GridCellClass);
	}

	if (ARecallGridCellActor* ChildActor = Cast<ARecallGridCellActor>(Component->GetChildActor()))
	{
		ChildActor->SetCellCoordinates(
			WrapCellCoordinate(Position.X, GridSizeX), WrapCellCoordinate(Position.Y, GridSizeY));
		ChildActor->SetCellSize(CellSize, CellSize);
	}
}

FIntPoint ARecallGridActor::GetCellPositionWithBorder(int32 Index) const
{
	// The grid cells first, like the cell indices, so adding a border does not move them.
	if (Index < GetTotalCellCount())
	{
		return FIntPoint(Index % GridSizeX, Index / GridSizeX);
	}

	// Then the rows above the grid, the columns on both sides, and the rows below the grid.
	const int32 RowSize = GridSizeX + BorderSize * 2;
	Index -= GetTotalCellCount();
	if (Index < BorderSize * RowSize)
	{
		return FIntPoint(Index % RowSize - BorderSize, Index / RowSize - BorderSize);
	}

	Index -= BorderSize * RowSize;
	if (Index < GridSizeY * BorderSize * 2)
	{
		const int32 Column = Index % (BorderSize * 2);
		return FIntPoint(Column < BorderSize ? Column - BorderSize : GridSizeX + Column - BorderSize,
			Index / (BorderSize * 2));
	}

	Index -= GridSizeY * BorderSize * 2;
	return FIntPoint(Index % RowSize - BorderSize, GridSizeY + Index / RowSize);
}

int32 ARecallGridActor::GetCellIndexWithBorder(int32 PosX, int32 PosY) const
{
	if (PosX < -BorderSize || PosX >= GridSizeX + BorderSize || PosY < -BorderSize || PosY >= GridSizeY + BorderSize)
	{
		return INDEX_NONE;
	}

	if (PosX >= 0 && PosX < GridSizeX && PosY >= 0 && PosY < GridSizeY)
	{
		return PosY * GridSizeX + PosX;
	}

	const int32 RowSize = GridSizeX + BorderSize * 2;
	int32 Index = GetTotalCellCount();
	if (PosY < 0)
	{
		return Index + (PosY + BorderSize) * RowSize + PosX + BorderSize;
	}

	Index += BorderSize * RowSize;
	if (PosY < GridSizeY)
	{
		const int32 Column = PosX < 0 ? PosX + BorderSize : PosX - GridSizeX + BorderSize;
		return Index + PosY * BorderSize * 2 + Column;
	}

	Index += GridSizeY * BorderSize * 2;
	return Index + (PosY - GridSizeY) * RowSize + PosX + BorderSize;
}

UChildActorComponent* ARecallGridActor::CreateCell(const FVector& RelativeLocation)
{
	UChildActorComponent* Component = NewObject<UChildActorComponent>(this);
	Component->SetupAttachment(RootComponent, NAME_None);
	Component->SetRelativeLocation(RelativeLocation);
	Component->RegisterComponent();
	Component->SetChildActorClass(GridCellClass);
	return Component;
}

ARecallGridCellActor* ARecallGridActor::GetGridCell(int32 PosX, int32 PosY) const
{
	const int32 Index = GetCellIndexWithBorder(PosX, PosY);
	if (Index == INDEX_NONE || Index >= FilledCellCount || !IsValid(ChildActorComponents[Index]))
	{
		return nullptr;
	}

	return Cast<ARecallGridCellActor>(ChildActorComponents[Index]->GetChildActor());
}

ARecallGridCellActor* ARecallGridActor::GetGridCellFromWorldPosition(const FVector& WorldPosition) const
{
	const FVector LocalPosition = GetActorTransform().InverseTransformPosition(WorldPosition);
	return GetGridCell(FMath::FloorToInt(LocalPosition.X / CellSize), FMath::FloorToInt(LocalPosition.Y / CellSize));
}

int32 ARecallGridActor::GetGridCellIndex(int32 PosX, int32 PosY) const
{
	if (PosX < 0 || PosX >= GridSizeX || PosY < 0 || PosY >= GridSizeY)
	{
		return INDEX_NONE;	
	}
	
	return GridSizeX * PosY + PosX;
}

int32 ARecallGridActor::GetGridCellIndexFromWorldPosition(const FVector& WorldPosition) const
{
	// Convert world position to local position relative to the grid actor
	const FVector LocalPosition = GetActorTransform().InverseTransformPosition(WorldPosition);
	
	// Calculate grid coordinates based on cell size
	const int32 PosX = FMath::FloorToInt(LocalPosition.X / CellSize);
	const int32 PosY = FMath::FloorToInt(LocalPosition.Y / CellSize);
	
	// Return the cell index using the existing method
	return GetGridCellIndex(PosX, PosY);
}

FVector ARecallGridActor::GetGridPosition(int32 CellIndex) const
{
	if (CellIndex < 0 || CellIndex >= GetTotalCellCount())
	{
		return FVector::ZeroVector;
	}

	// Does not use the cells, they may not be filled yet.
	const int32 PosX = CellIndex % GridSizeX;
	const int32 PosY = CellIndex / GridSizeX;
	return GetActorTransform().TransformPosition(FVector((PosX + 0.5f) * CellSize, (PosY + 0.5f) * CellSize, 0.f));
}

int32 ARecallGridActor::GetGridCenterCellIndex() const
{
	const int32 PosX = GridSizeX / 2;
	const int32 PosY = GridSizeY / 2;
	return GetGridCellIndex(PosX, PosY);
}
