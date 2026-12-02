// Copyright (C) 2024 Van de Walle Bastien
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
// http://www.apache.org/licenses/LICENSE-2.0

#pragma once

#include "System/Entity/RecallEntityAsyncSpawnTypes.h"

#include "RecallGridCursorSpawnCommand.generated.h"

/**
 * Links the spawned cursor entity and its owner (FRecallGridCursorOwnerFragment::CursorEntity),
 * and adds the faction tags of the owner to the cursor if it has a gameplay tag fragment.
 */
USTRUCT()
struct RECALLGRIDSELECTION_API FRecallGridCursorSpawnCommand : public FRecallEntityAsyncSpawnCommand
{
	GENERATED_BODY()

public:
	UPROPERTY(VisibleAnywhere)
	FMassEntityHandle CursorOwnerEntity;

	// FRecallEntityAsyncSpawnCommand implementation Begin
public:
	virtual void OnSpawn(FMassEntityManager& System, const TArray<FMassEntityHandle>& Entities) const override;
	// FRecallEntityAsyncSpawnCommand implementation End
};
