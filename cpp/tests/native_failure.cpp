#include "check.hpp"

using namespace opendoors;
static tODControl control{};
static std::string_view scenario;
static int exits, starts;

extern "C" tODControl* ODCALL od_control_get() { return &control; }
extern "C" BOOL ODCALL od_set_telnet_binary_fallback(BOOL rx, BOOL tx)
{
    CHECK(!starts && rx && !tx);
    return true;
}
extern "C" BOOL ODCALL od_carrier()
{
    CHECK(control.od_error == 0);
    if (scenario == "carrier_error")
        control.od_error = ERR_GENERALFAILURE;
    return false;
}
extern "C" tODSendResult ODCALL od_send(const void*, INT size, INT* accepted, tODMilliSec timeout)
{
    CHECK(size == 4 && control.od_error == 0);
    CHECK(timeout == (scenario == "partial" ? 1u : OD_NO_TIMEOUT));
    *accepted = 2;
    if (scenario == "interrupted")
        control.od_before_exit();
    control.od_error = ERR_GENERALFAILURE;
    return OD_SEND_ERROR;
}
extern "C" BOOL ODCALL od_reserve_configure(const char*) { return true; }
extern "C" BOOL ODCALL od_log_open()
{
    CHECK(starts == 1 && scenario == "log_open");
    control.od_error = ERR_FILEOPEN;
    return false;
}
extern "C" void ODCALL od_init()
{
    ++starts;
    if (scenario == "startup")
        control.od_error = ERR_GENERALFAILURE;
    if (scenario == "disconnect")
        control.od_before_exit();
}
extern "C" void ODCALL od_kernel() {}
extern "C" void ODCALL od_exit(INT status, BOOL hangup)
{
    CHECK(!status && !hangup);
    CHECK(control.od_error == 0);
    ++exits;
    control.od_before_exit();
    if (scenario == "shutdown" || scenario == "both")
        control.od_error = ERR_FILEOPEN;
}

int main(int argc, char** argv)
{
    CHECK(argc == 2);
    scenario = argv[1];
    auto cfg = door::builder().silent().local();
    if (scenario == "startup" || scenario == "disconnect") {
        expect(scenario == "startup" ? errc::initialization : errc::session_ended,
               [&] { cfg.open(); });
        CHECK(exits == 0);
    } else if (scenario == "log_open") {
        auto e = expect(errc::native, [&] { cfg.log_file("missing/log").open(); });
        CHECK(e.native_code() == ERR_FILEOPEN && exits == 1);
    } else if (scenario == "carrier_error" || scenario == "lost") {
        auto d = door::builder().notifications().telnet_binary_fallback(telnet_binary::receive).open();
        control.baud = 9600;
        control.od_error = ERR_UNSUPPORTED;
        if (scenario == "lost") {
            CHECK(d.connection() == connection::disconnected);
            CHECK(d.connection() == connection::disconnected);
            auto events = d.drain_notifications();
            CHECK(events.size() == 1 && events.front().kind == notification_kind::disconnected);
        } else
            CHECK(expect(errc::native, [&] { d.connection(); }).native_code() == ERR_GENERALFAILURE);
    } else if (scenario == "partial" || scenario == "interrupted") {
        auto d = door::builder().open();
        control.baud = 9600;
        std::array<std::byte, 4> bytes{};
        try {
            if (scenario == "partial")
                d.write_raw(bytes, std::chrono::nanoseconds(1));
            else
                d.write_raw(bytes);
            CHECK(false);
        }
        catch (const send_error& e) {
            CHECK(e.accepted() == 2);
            CHECK(e.code() == (scenario == "partial" ? errc::native : errc::session_ended));
        }
    } else if (scenario == "stale") {
        cfg.run([](door&) { control.od_error = ERR_UNSUPPORTED; });
    } else if (scenario == "both") {
        try {
            cfg.run([](door&) { throw 33; });
            CHECK(false);
        } catch (const cleanup_error& e) {
            CHECK(e.code() == errc::cleanup);
            try { std::rethrow_exception(e.application()); }
            catch (int value) { CHECK(value == 33); }
            auto failure = expect(errc::native, [&] { std::rethrow_exception(e.cleanup()); });
            CHECK(failure.native_code() == ERR_FILEOPEN);
        }
    } else {
        auto d = cfg.open();
        auto e = expect(errc::native, [&] { d.finish(); });
        CHECK(e.operation() == "shutdown" && e.native_code() == ERR_FILEOPEN);
        d.finish();
    }
    expect(errc::already_initialized, [&] { cfg.open(); });
    CHECK(starts == 1);
    CHECK(exits == (scenario == "startup" || scenario == "disconnect" || scenario == "interrupted" ? 0 : 1));
    std::cout << "completed\n";
}
