// SPDX-License-Identifier: GPL-3.0-or-later
#include <doctest.h>

#include "core/discovery_reply.hpp"
#include "core/ini_edit.hpp"

using namespace dcdu;

TEST_CASE("discovery_reply_is_parsed") {
    const auto d = parse_discovery_reply(
        "XTE-DCDU! name=xte-dcdu id=A1B2C3 port=4711 fw=1.0.0 busy=1\n", "192.168.1.50");
    REQUIRE(d.has_value());
    CHECK(d->ip == "192.168.1.50");
    CHECK(d->name == "xte-dcdu");
    CHECK(d->id == "A1B2C3");
    CHECK(d->port == 4711);
    CHECK(d->fw == "1.0.0");
    CHECK(d->busy);
}

TEST_CASE("discovery_reply_rejects_other_traffic_and_bad_ports") {
    CHECK_FALSE(parse_discovery_reply("XTE-DCDU?", "1.2.3.4").has_value());
    CHECK_FALSE(parse_discovery_reply("hello", "1.2.3.4").has_value());
    const auto d = parse_discovery_reply("XTE-DCDU! port=99999 extra=1 junk", "1.2.3.4");
    REQUIRE(d.has_value());
    CHECK(d->port == 4711);
}

TEST_CASE("pick_display_prefers_id_then_free") {
    std::vector<FoundDisplay> v(3);
    v[0].id = "AAA"; v[0].busy = true;
    v[1].id = "BBB";
    v[2].id = "CCC";
    CHECK(pick_display(v, "CCC")->id == "CCC");
    CHECK(pick_display(v, "")->id == "BBB");
    CHECK(pick_display(v, "ZZZ")->id == "BBB");
    CHECK_FALSE(pick_display({}, "").has_value());
    CHECK(is_auto_host("AUTO"));
    CHECK(is_auto_host(""));
    CHECK_FALSE(is_auto_host("192.168.1.2"));
}

TEST_CASE("ini_set_replaces_adds_and_appends") {
    const std::string in = "; head\n[glassout]\npanel = OLD ; note\nport = 8787\n\n[esp]\nhost = 1.2.3.4\n";
    CHECK(ini_set(in, "glassout", "panel", "CPT DCDU") ==
          "; head\n[glassout]\npanel = CPT DCDU\nport = 8787\n\n[esp]\nhost = 1.2.3.4\n");
    CHECK(ini_set(in, "ESP", "id", "A1") ==
          "; head\n[glassout]\npanel = OLD ; note\nport = 8787\n\n[esp]\nhost = 1.2.3.4\nid = A1\n");
    CHECK(ini_set(in, "sim", "simconnect_dll", "C:\\x.dll") ==
          in + "\n[sim]\nsimconnect_dll = C:\\x.dll\n");
    CHECK(ini_set("[a]\r\nk = 1\r\n", "a", "k", "2") == "[a]\r\nk = 2\r\n");
}
