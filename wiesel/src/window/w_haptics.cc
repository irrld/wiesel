//
//   Copyright 2026 Metehan Gezer
//
//    Licensed under the Apache License, Version 2.0 (the "License");
//    you may not use this file except in compliance with the License.
//    You may obtain a copy of the License at
//
//        http://www.apache.org/licenses/LICENSE-2.0
//

#include "window/w_haptics.h"

#include <algorithm>
#include <cmath>

namespace wiesel {

std::vector<HapticEvent> CleanHaptics(std::span<const HapticEvent> pattern) {
  // The longest one Core Haptics plays
  constexpr float kMaxSeconds = 30.0f;
  std::vector<HapticEvent> cleaned;
  cleaned.reserve(pattern.size());
  for (const HapticEvent& event : pattern) {
    const bool is_finite =
        std::isfinite(event.time) && std::isfinite(event.duration) &&
        std::isfinite(event.intensity) && std::isfinite(event.sharpness);
    if (is_finite && event.intensity > 0.0f) {
      cleaned.push_back(
          {.time = std::max(event.time, 0.0f),
           .duration = std::clamp(event.duration, 0.0f, kMaxSeconds),
           .intensity = std::min(event.intensity, 1.0f),
           .sharpness = std::clamp(event.sharpness, 0.0f, 1.0f)});
    }
  }
  return cleaned;
}

}  // namespace wiesel
