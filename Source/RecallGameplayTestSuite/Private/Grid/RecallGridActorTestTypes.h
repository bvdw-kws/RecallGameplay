// Copyright (C) 2024 Van de Walle Bastien
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
// http://www.apache.org/licenses/LICENSE-2.0

#pragma once

#include "Actor/RecallGridActor.h"
#include "Actor/RecallGridCellActor.h"
#include "Components/BoxComponent.h"
#include "Components/ChildActorComponent.h"
#include "Input/RecallGridSelectionInputTypes.h"

#include "RecallGridActorTestTypes.generated.h"

struct FRecallGridTestInput
{
	ERecallGridSelectionInputType Type = ERecallGridSelectionInputType::None;
	FIntVector Coordinates = FIntVector::ZeroValue;

	bool operator==(const FRecallGridTestInput& Other) const
	{
		return Type == Other.Type && Coordinates == Other.Coordinates;
	}
};

/** Records the selection inputs instead of sending them to the player controller. */
UCLASS(NotBlueprintable, NotPlaceable, HideDropdown)
class ARecallGridTestCellActor : public ARecallGridCellActor
{
	GENERATED_UCLASS_BODY()

public:
	TArray<FRecallGridTestInput> SentInputs;

	const FIntVector& GetCellCoordinates() const { return CellCoordinates; }
	FVector GetBoxExtent() const { return BoxComponent->GetUnscaledBoxExtent(); }

	void BeginHover() { OnBeginCursorOver.Broadcast(this); }
	void EndHover() { OnEndCursorOver.Broadcast(this); }

protected:
	virtual void SendGridSelectionInput(ERecallGridSelectionInputType Type, const FIntVector& Coordinates) override
	{
		SentInputs.Add({ Type, Coordinates });
	}
};

/** Cell which is hidden and without collision by default. */
UCLASS(NotBlueprintable, NotPlaceable, HideDropdown)
class ARecallGridTestHiddenCellActor : public ARecallGridTestCellActor
{
	GENERATED_UCLASS_BODY()
};

/** Gives access to the cells, and to the settings which can only be edited on the actor. */
UCLASS(NotBlueprintable, NotPlaceable, HideDropdown)
class ARecallGridTestActor : public ARecallGridActor
{
	GENERATED_UCLASS_BODY()

public:
	void SetSettings(TSubclassOf<ARecallGridCellActor> InCellClass, const FIntPoint& InGridSize,
		const int32 InPrespawnedCellCount)
	{
		GridCellClass = InCellClass;
		GridSizeX = InGridSize.X;
		GridSizeY = InGridSize.Y;
		PrespawnedCellCount = InPrespawnedCellCount;
	}

	/** With 0, each tick fills exactly one cell. */
	void SetMaxFillTimeMs(const float InMaxFillTimeMs) { MaxFillTimeMs = InMaxFillTimeMs; }
	float GetMaxFillTimeMs() const { return MaxFillTimeMs; }

	const TArray<TObjectPtr<UChildActorComponent>>& GetCellComponents() const { return ChildActorComponents; }
	int32 GetFilledCellCount() const { return FilledCellCount; }
	int32 GetCellCount() const { return (GridSizeX + BorderSize * 2) * (GridSizeY + BorderSize * 2); }
	int32 GetSpareCellCount() const { return ChildActorComponents.Num() - GetCellCount(); }

	/** The cells are filled and the spare cells are disabled. */
	bool IsUpdated() const { return FilledCellCount == GetCellCount() && EnabledCellCount <= GetCellCount(); }

	/** Spare cells which are not disabled yet. */
	int32 GetEnabledSpareCellCount() const
	{
		int32 Count = 0;
		for (int32 Index = GetCellCount(); Index < ChildActorComponents.Num(); ++Index)
		{
			const AActor* Cell = ChildActorComponents[Index] ? ChildActorComponents[Index]->GetChildActor() : nullptr;
			Count += Cell && (!Cell->IsHidden() || Cell->GetActorEnableCollision()) ? 1 : 0;
		}
		return Count;
	}

	ARecallGridTestCellActor* GetTestCell(const int32 PosX, const int32 PosY) const
	{
		return Cast<ARecallGridTestCellActor>(GetGridCell(PosX, PosY));
	}
};
