// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 Jeno081209

#pragma once

/**
 * @file Export.hpp
 * @brief Symbol visibility helpers for the preloader SDK.
 */

#if defined(__GNUC__) || defined(__clang__)
#define PL_EXPORT [[maybe_unused]] __attribute__((visibility("default")))
#else
#define PL_EXPORT [[maybe_unused]]
#endif

