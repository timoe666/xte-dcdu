// SPDX-License-Identifier: GPL-3.0-or-later
#include "io/discovery.hpp"

#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>

#include <chrono>
#include <set>

#include "io/log.hpp"
#include "io/winsock.hpp"

namespace dcdu {
namespace {

// Directed broadcast address of every IPv4 interface that is up (e.g. 192.168.20.255).
// Some Windows setups send 255.255.255.255 out of one adapter only, so both are used.
std::vector<in_addr> broadcast_addresses() {
    std::vector<in_addr> out;
    ULONG size = 16 * 1024;
    std::vector<unsigned char> buf(size);
    auto* info = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buf.data());
    const ULONG flags = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER;
    ULONG rc = GetAdaptersAddresses(AF_INET, flags, nullptr, info, &size);
    if (rc == ERROR_BUFFER_OVERFLOW) {
        buf.resize(size);
        info = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buf.data());
        rc = GetAdaptersAddresses(AF_INET, flags, nullptr, info, &size);
    }
    if (rc != NO_ERROR) return out;
    for (auto* a = info; a; a = a->Next) {
        if (a->OperStatus != IfOperStatusUp || a->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
        for (auto* u = a->FirstUnicastAddress; u; u = u->Next) {
            if (u->Address.lpSockaddr->sa_family != AF_INET) continue;
            const auto* sin = reinterpret_cast<const sockaddr_in*>(u->Address.lpSockaddr);
            const ULONG plen = u->OnLinkPrefixLength;
            if (plen == 0 || plen >= 32) continue;
            const ULONG host_mask = 0xFFFFFFFFu >> plen;
            in_addr b = sin->sin_addr;
            b.s_addr = htonl(ntohl(b.s_addr) | host_mask);
            out.push_back(b);
        }
    }
    return out;
}

std::string to_ip(const sockaddr_in& a) {
    char s[INET_ADDRSTRLEN] = {};
    inet_ntop(AF_INET, &a.sin_addr, s, sizeof s);
    return s;
}

std::vector<FoundDisplay> udp_discover(int timeout_ms) {
    std::vector<FoundDisplay> found;
    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) return found;
    BOOL yes = TRUE;
    setsockopt(s, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<const char*>(&yes), sizeof yes);

    std::vector<in_addr> targets = broadcast_addresses();
    in_addr all{};
    all.s_addr = INADDR_BROADCAST;
    targets.push_back(all);
    for (const in_addr& t : targets) {
        sockaddr_in to{};
        to.sin_family = AF_INET;
        to.sin_port = htons(kDiscoveryPort);
        to.sin_addr = t;
        sendto(s, kDiscoveryRequest.data(), static_cast<int>(kDiscoveryRequest.size()), 0,
               reinterpret_cast<const sockaddr*>(&to), sizeof to);
    }

    std::set<std::string> seen;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
    for (;;) {
        const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(
                              deadline - std::chrono::steady_clock::now()).count();
        if (left <= 0) break;
        fd_set rd;
        FD_ZERO(&rd);
        FD_SET(s, &rd);
        timeval tv{static_cast<long>(left / 1000), static_cast<long>((left % 1000) * 1000)};
        if (select(0, &rd, nullptr, nullptr, &tv) != 1) break;
        char buf[256];
        sockaddr_in from{};
        int flen = sizeof from;
        const int n = recvfrom(s, buf, static_cast<int>(sizeof buf) - 1, 0, reinterpret_cast<sockaddr*>(&from), &flen);
        if (n <= 0) continue;
        const std::string ip = to_ip(from);
        if (auto d = parse_discovery_reply(std::string_view(buf, static_cast<size_t>(n)), ip))
            if (seen.insert(ip).second) found.push_back(std::move(*d));
    }
    closesocket(s);
    return found;
}

std::vector<FoundDisplay> mdns_lookup() {
    std::vector<FoundDisplay> found;
    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* list = nullptr;
    if (getaddrinfo("xte-dcdu.local", nullptr, &hints, &list) == 0 && list) {
        FoundDisplay d;
        d.ip = to_ip(*reinterpret_cast<const sockaddr_in*>(list->ai_addr));
        d.name = "xte-dcdu";
        found.push_back(d);
        freeaddrinfo(list);
    }
    return found;
}

}  // namespace

std::vector<FoundDisplay> discover_displays(int timeout_ms, bool try_mdns) {
    ensure_winsock();
    auto found = udp_discover(timeout_ms);
    if (found.empty() && try_mdns) {
        found = mdns_lookup();
        if (!found.empty()) log::verbose("display: found %s via xte-dcdu.local", found[0].ip.c_str());
    }
    return found;
}

}  // namespace dcdu
