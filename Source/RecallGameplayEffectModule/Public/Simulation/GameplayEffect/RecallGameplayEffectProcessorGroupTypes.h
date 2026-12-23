// Copyright (C) 2024 Van de Walle Bastien
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
// http://www.apache.org/licenses/LICENSE-2.0

#pragma once

#include "CoreMinimal.h"

namespace Recall::GameplayEffect::ProcessorGroupNames
{

	/**
	 * Ticks the gameplay effects (PrePhysics). Expired effects remove their attribute modifiers and gameplay tags, so
	 * order the processors that add effects before this group, and the ones that read the result after it.
	 */
	const FName GameplayEffectTick			= FName(TEXT("RecallGameplayEffectTick"));

} // namespace Recall::GameplayEffect::ProcessorGroupNames
