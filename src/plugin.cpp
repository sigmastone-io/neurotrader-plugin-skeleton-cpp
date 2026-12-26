// SPDX-FileCopyrightText: 2026 Sigmastone OÜ
// SPDX-License-Identifier: MIT-0

// The plugin: the library that Neurotrader loads. This line is everything that crosses to
// Neurotrader. A library can publish several algorithms: name every class here, separated by
// commas.

#include "algorithm.hpp"

NEUROTRADER_EXPORT_ALGORITHMS(Trend);
