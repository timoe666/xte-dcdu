// SPDX-License-Identifier: GPL-3.0-or-later
// SimConnect backend: writes L:vars on the user aircraft by naming them in a data
// definition ("L:<name>", unit "number"), then SetDataOnSimObject. Reconnects every 5 s
// while the simulator is not running. SimConnect.dll is loaded at run time
// (io/simconnect_dyn): without it the link simply never connects.
#include <windows.h>

#include <map>

#include "io/log.hpp"
#include "io/sim_link_factory.hpp"
#include "io/simconnect_dyn.hpp"

namespace dcdu {
namespace {

constexpr int64_t kRetryMs = 5000;

class SimConnectLink : public SimLink {
public:
    SimConnectLink(Clock clock, std::filesystem::path dll)
        : clock_(std::move(clock)), api_(simconnect::load(dll)) {}
    ~SimConnectLink() override { close(); }

    void poll() override {
        if (!api_.loaded()) return;
        if (!handle_) {
            if (clock_() < next_try_ms_) return;
            next_try_ms_ = clock_() + kRetryMs;
            if (SUCCEEDED(api_.Open(&handle_, "msfs-dcdu-bridge", nullptr, 0, nullptr, 0))) {
                log::info("SimConnect: connected");
            } else {
                handle_ = nullptr;
                log::verbose("SimConnect: simulator not running, retrying in 5 s");
            }
            return;
        }
        simconnect::Recv* msg = nullptr;
        DWORD size = 0;
        while (handle_ && SUCCEEDED(api_.GetNextDispatch(handle_, &msg, &size)) && msg) {
            if (msg->id == simconnect::kRecvIdQuit) {
                log::info("SimConnect: simulator closed");
                close();
            } else if (msg->id == simconnect::kRecvIdException) {
                const auto* ex = static_cast<const simconnect::RecvException*>(msg);
                log::warn("SimConnect: exception %lu (send id %lu)", ex->exception, ex->send_id);
            }
        }
    }

    bool connected() const override { return handle_ != nullptr; }

    bool set_lvar(const std::string& name, double value) override {
        if (!handle_) return false;
        auto it = defs_.find(name);
        if (it == defs_.end()) {
            const auto id = static_cast<DWORD>(defs_.size() + 1);
            const std::string var = "L:" + name;
            if (FAILED(api_.AddToDataDefinition(handle_, id, var.c_str(), "number",
                                                simconnect::kDataTypeFloat64, 0.0f,
                                                simconnect::kUnused))) {
                fail("AddToDataDefinition");
                return false;
            }
            it = defs_.emplace(name, id).first;
        }
        if (FAILED(api_.SetDataOnSimObject(handle_, it->second, simconnect::kObjectIdUser, 0, 0,
                                           sizeof value, &value))) {
            fail("SetDataOnSimObject");
            return false;
        }
        return true;
    }

private:
    Clock clock_;
    const simconnect::Api& api_;
    HANDLE handle_ = nullptr;
    int64_t next_try_ms_ = 0;
    std::map<std::string, DWORD> defs_;  // per connection

    // A failed call usually means the pipe to the simulator is gone: reconnect.
    void fail(const char* call) {
        log::warn("SimConnect: %s failed, reconnecting", call);
        close();
    }

    void close() {
        if (handle_) api_.Close(handle_);
        handle_ = nullptr;
        defs_.clear();
    }
};

}  // namespace

std::unique_ptr<SimLink> make_sim_link(Clock clock, const std::string& simconnect_dll) {
    return std::make_unique<SimConnectLink>(std::move(clock), simconnect::utf8_path(simconnect_dll));
}

bool simconnect_available(const std::string& simconnect_dll) {
    return simconnect::load(simconnect::utf8_path(simconnect_dll)).loaded();
}

const char* sim_backend_name() { return "SimConnect (loaded at run time)"; }

}  // namespace dcdu
