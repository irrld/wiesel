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

#include <string>
#include <vector>

namespace wiesel {

// Whether macOS or iOS trusts a server called `host`, by the certificates it
// showed, its own first, each in DER. Only there: a phone has no file with the
// authorities it trusts.
bool IsTrustedByApple(const std::vector<std::string>& certificates,
                      const std::string& host);

}  // namespace wiesel
