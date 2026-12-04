/*
 * This file is part of Perastage.
 * Copyright (C) 2025 Luisma Peramato
 *
 * Perastage is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Perastage is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Perastage. If not, see <https://www.gnu.org/licenses/>.
 */
#pragma once

#include "mvr_merge_analyzer.h"

namespace mvr {

// Applies an analyzed imported scene merge into the target scene.
MvrSceneMergeResult ApplyImportedSceneMerge(MvrScene &target,
                                            const MvrScene &imported,
                                            const MvrMergeAnalysis &analysis);

// Computes the final scene topology without publishing imported resources.
MvrSceneMergeResult ProjectImportedSceneMerge(MvrScene &target, const MvrScene &imported,
                                              const MvrMergeAnalysis &analysis);

} // namespace mvr
