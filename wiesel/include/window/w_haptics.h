//
//   Copyright 2026 Metehan Gezer
//
//    Licensed under the Apache License, Version 2.0 (the "License");
//    you may not use this file except in compliance with the License.
//    You may obtain a copy of the License at
//
//        http://www.apache.org/licenses/LICENSE-2.0
//

#pragma once

#include <span>
#include <vector>

namespace wiesel {

// One thing to feel in a pattern, in the order of HapticEvent in Input.cs.
struct HapticEvent {
  float time = 0.0f;       // in seconds after the pattern started
  float duration = 0.0f;   // in seconds, 0 is a single tap
  float intensity = 0.0f;  // from 0 to 1
  float sharpness = 0.0f;  // from 0 to 1, dull to crisp
};

// Keeps every event within what a device takes, and leaves out what nobody
// would feel.
std::vector<HapticEvent> CleanHaptics(std::span<const HapticEvent> pattern);

}  // namespace wiesel
