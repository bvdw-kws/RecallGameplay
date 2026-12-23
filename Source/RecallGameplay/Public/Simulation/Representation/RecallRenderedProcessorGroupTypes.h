// Copyright (C) 2024 Van de Walle Bastien
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
// http://www.apache.org/licenses/LICENSE-2.0

#pragma once

#include "CoreMinimal.h"

namespace Recall::Representation::ProcessorGroupNames
{

	/**
	 * Adds and removes FRecallRenderedTag from the view cameras (FrameEnd). The tag changes the archetype of the entities,
	 * so it also changes the order of the queries: a processor that moves entities or changes the cameras in FrameEnd must
	 * execute before this group, otherwise the tag can be updated one frame later on some clients.
	 */
	const FName RenderedTag					= FName(TEXT("RecallRenderedTag"));

} // namespace Recall::Representation::ProcessorGroupNames
