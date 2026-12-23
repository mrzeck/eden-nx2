// SPDX-FileCopyrightText: Copyright 2026 Eden Emulator Project
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cstddef>
#include <span>
#include <string_view>
#include <vector>

#include "common/common_types.h"

namespace Common {

/// One logical processor as the host reports it.
struct LogicalProcessor {
    /// What the host's affinity call takes (a CPU set id on Windows).
    u32 id;
    /// The physical core: equal for SMT siblings.
    u32 core;
    /// Higher is faster. Equal on every processor of a CPU that is not hybrid.
    u8 efficiency_class;
};

/// Physical cores of the fastest class needed before the GPU threads are pinned.
constexpr std::size_t MinCoresForGpuThreadPinning = 6;
/// Physical cores of the fastest class needed before GPURender also gets its own core.
constexpr std::size_t MinCoresForRenderThreadPinning = 7;

/// Logical processor ids for each pinned role. All are empty when the host has fewer than
/// MinCoresForGpuThreadPinning performance cores. `render` is only filled when the host has at
/// least MinCoresForRenderThreadPinning performance cores.
struct GpuThreadPinning {
    std::size_t performance_cores{};
    std::vector<u32> front;
    std::vector<u32> back;
    std::vector<u32> render;
    std::vector<u32> guest;
};

/// The split GPU thread's front and back (and render when enough cores exist) each get a whole
/// physical performance core, so no SMT sibling shares it, and the guest cores get the remaining
/// performance cores. Core 0 takes most interrupts, so the GPU threads get the next cores.
[[nodiscard]] GpuThreadPinning PlanGpuThreadPinning(std::span<const LogicalProcessor> processors);

/// The CPUs of a Linux sysfs CPU list such as "0-3,8,10-11", in order. Empty for an empty or
/// malformed list.
[[nodiscard]] std::vector<u32> ParseCpuList(std::string_view list);

} // namespace Common
