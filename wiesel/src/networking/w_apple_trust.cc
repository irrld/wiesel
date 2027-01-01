//
//   Copyright 2026 Metehan Gezer
//
//    Licensed under the Apache License, Version 2.0 (the "License");
//    you may not use this file except in compliance with the License.
//    You may obtain a copy of the License at
//
//        http://www.apache.org/licenses/LICENSE-2.0
//

#ifdef __APPLE__

#include "networking/w_apple_trust.h"

#include <Security/Security.h>

#include <memory>

namespace wiesel {

namespace {

struct Releaser {
  void operator()(CFTypeRef object) const { CFRelease(object); }
};

// What a function called Create gave, released at the end.
template <typename Ref>
using Owned = std::unique_ptr<std::remove_pointer_t<Ref>, Releaser>;

}  // namespace

bool IsTrustedByApple(const std::vector<std::string>& certificates,
                      const std::string& host) {
  if (certificates.empty() || host.empty()) {
    return false;
  }
  const Owned<CFMutableArrayRef> chain(
      CFArrayCreateMutable(nullptr, 0, &kCFTypeArrayCallBacks));
  for (const std::string& certificate : certificates) {
    const Owned<CFDataRef> data(CFDataCreate(
        nullptr, reinterpret_cast<const UInt8*>(certificate.data()),
        static_cast<CFIndex>(certificate.size())));
    const Owned<SecCertificateRef> parsed(
        SecCertificateCreateWithData(nullptr, data.get()));
    if (!parsed) {
      return false;
    }
    CFArrayAppendValue(chain.get(), parsed.get());
  }
  const Owned<CFStringRef> name(CFStringCreateWithCString(
      nullptr, host.c_str(), kCFStringEncodingUTF8));
  if (!name) {
    return false;
  }
  // Checks the name as well.
  const Owned<SecPolicyRef> policy(SecPolicyCreateSSL(true, name.get()));
  SecTrustRef created = nullptr;
  if (!policy || SecTrustCreateWithCertificates(chain.get(), policy.get(),
                                                &created) != errSecSuccess) {
    return false;
  }
  const Owned<SecTrustRef> trust(created);
  return SecTrustEvaluateWithError(trust.get(), nullptr);
}

}  // namespace wiesel

#endif
