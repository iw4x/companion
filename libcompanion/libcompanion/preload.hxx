// Copyright (c) the IW4x authors (see the AUTHORS file).
// SPDX-License-Identifier: GPL-3.0-only WITH AdditionRef-IW4x-Exception-1.1

#pragma once

#include <string_view>

namespace companion
{
  // Linux module preload layout, which the module and the companion program
  // share.
  //
  // The module is installed into the preload_directory subdirectory of the
  // library installation directory, in a subdirectory for each $PLATFORM
  // as preload_file. The companion program preloads it as
  // <directory>/$PLATFORM/<file>, which the dynamic linker expands to i686
  // in the 32-bit Steam client and to x86_64, haswell, or xeon_phi in the
  // 64-bit one (see the libcompanion buildfile). The companion program
  // checks the installation by the preload_platform module, which every
  // installation has.
  //
  inline constexpr std::string_view preload_directory ("companion");
  inline constexpr std::string_view preload_platform  ("i686");
  inline constexpr std::string_view preload_file      ("libcompanion.so");
}
