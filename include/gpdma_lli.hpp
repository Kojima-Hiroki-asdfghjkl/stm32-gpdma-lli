// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Hiroki Kojima

#pragma once

#define GPDMA_LLI_VERSION_MAJOR 2
#define GPDMA_LLI_VERSION_MINOR 0
#define GPDMA_LLI_VERSION_PATCH 0

namespace gpdma
{
    inline constexpr int version_major = GPDMA_LLI_VERSION_MAJOR;
    inline constexpr int version_minor = GPDMA_LLI_VERSION_MINOR;
    inline constexpr int version_patch = GPDMA_LLI_VERSION_PATCH;
}

#include "gpdma/lli_t.hpp"
#include "gpdma/registers.hpp"
#include "gpdma/chain.hpp"
#include "gpdma/types.hpp"
#include "gpdma/group.hpp"
#include "gpdma/check.hpp"
#include "gpdma/step.hpp"
#include "gpdma/dispatch.hpp"
#include "gpdma/loader.hpp"
