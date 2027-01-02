//
//   Copyright 2026 Metehan Gezer
//
//    Licensed under the Apache License, Version 2.0 (the "License");
//    you may not use this file except in compliance with the License.
//    You may obtain a copy of the License at
//
//        http://www.apache.org/licenses/LICENSE-2.0
//

#include "util/w_platform.h"

#if defined(__APPLE__) && defined(WIESEL_PHONE)

#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <sys/socket.h>
#include <unistd.h>

#include <random>

namespace wiesel {

// Lets iOS ask the player whether the app may reach other devices in the same
// network. There is no function for it, the question comes with the first
// packet to one of them. So this sends some to made up neighbors, as Apple's
// TN3179 does. Once answered it does nothing.
void AskForLocalNetworkIos() {
  ifaddrs* interfaces = nullptr;
  if (getifaddrs(&interfaces) != 0) {
    return;
  }
  std::random_device random;
  for (const ifaddrs* it = interfaces; it != nullptr; it = it->ifa_next) {
    if (it->ifa_addr == nullptr || it->ifa_addr->sa_family != AF_INET6 ||
        (it->ifa_flags & IFF_BROADCAST) == 0) {
      continue;
    }
    sockaddr_in6 neighbor = *reinterpret_cast<sockaddr_in6*>(it->ifa_addr);
    if (!IN6_IS_ADDR_LINKLOCAL(&neighbor.sin6_addr)) {
      continue;
    }
    for (int i = 8; i < 16; i++) {
      neighbor.sin6_addr.s6_addr[i] = static_cast<uint8_t>(random());
    }
    constexpr uint16_t kDiscardPort = 9;
    neighbor.sin6_port = htons(kDiscardPort);
    const int socket = ::socket(AF_INET6, SOCK_DGRAM, 0);
    if (socket >= 0) {
      sendto(socket, "", 1, MSG_DONTWAIT,
             reinterpret_cast<const sockaddr*>(&neighbor), sizeof(neighbor));
      close(socket);
    }
  }
  freeifaddrs(interfaces);
}

}  // namespace wiesel

#endif
