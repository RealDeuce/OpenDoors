#include "check.hpp"
#include <filesystem>

using namespace opendoors;
using namespace std::literals;

void configuration()
{
    for (auto arg : {"--bad", "--time", "-d", "-n", "--telnet-binary"}) {
        const char* args[] = {"test", arg};
        expect(errc::invalid_argument, [&] { door::builder().parse_args(2, args); });
    }
    for (auto arg : {"-h", "--help"}) {
        const char* args[] = {"test", arg};
        expect(errc::help_requested, [&] { door::builder().parse_args(2, args); });
    }
    expect(errc::invalid_argument, [] {
        launch_overrides policy;
        policy.graphics = static_cast<graphics_mode>(42);
        door::builder().overrides(policy).open();
    });
    expect(errc::invalid_argument, [] {
        launch_overrides policy;
        policy.rows = 0;
        door::builder().overrides(policy).open();
    });
    for (auto option : {"--columns", "--rows"}) {
        for (auto value : {"0", "-1", "65536", "80x25"}) {
            const char* args[] = {"test", option, value};
            expect(errc::invalid_argument, [&] { door::builder().parse_args(3, args); });
        }
    }
    for (auto mode : {"off", "ansi", "avatar", "rip"}) {
        const char* args[] = {"test", "--graphics", mode};
        door::builder().parse_args(3, args);
    }
    for (auto mode : {"on", "0", "1", "ascii", "ANSI", ""}) {
        const char* args[] = {"test", "--graphics", mode};
        expect(errc::invalid_argument, [&] { door::builder().parse_args(3, args); });
    }
    for (auto arg : {"65536", "1s", "-1", "", "99999999999999"}) {
        const char* args[] = {"test", "--node", arg};
        expect(errc::invalid_argument, [&] { door::builder().parse_args(3, args); });
    }
    for (auto arg : {"0", "-1", "12s", "", "18446744073709551616"}) {
        const char* args[] = {"test", "--socket", arg};
        expect(errc::invalid_argument, [&] { door::builder().parse_args(3, args); });
    }
    const char* conflict[] = {"test", "--handle", "3", "--socket", "4"};
    expect(errc::invalid_argument, [&] { door::builder().parse_args(5, conflict); });
    const char* invalid[] = {"test", "--telnet-binary", "on"};
    expect(errc::invalid_argument, [&] { door::builder().parse_args(3, invalid); });
    expect(errc::invalid_argument, [] { door::builder().parse_args(2, nullptr); });
    const char* numbered[] = {"test", "--local", "--node", "3"};
    door::builder().parse_args(4, numbered);
    const char* remote[] = {"test", "-n", "0", "--socket", "7"};
    door::builder().parse_args(5, remote);
    const char* local_remote[] = {"test", "--local", "--socket", "7"};
    expect(errc::invalid_argument, [&] { door::builder().parse_args(4, local_remote); });
    expect(errc::invalid_argument, [] { door::builder().node(-1).open(); });
    expect(errc::invalid_argument, [] { door::builder().node(65536).open(); });
    expect(errc::invalid_argument, [] { door::builder().program("", "").open(); });
    expect(errc::invalid_argument, [] { door::builder().program(std::string(40, 'a'), "").open(); });
    expect(errc::invalid_argument, [] { door::builder().program("a", std::string(40, 'v')).open(); });
    expect(errc::invalid_argument, [] { door::builder().max_time(1441min).open(); });
    expect(errc::invalid_argument, [] { door::builder().max_time(-1min).open(); });
    expect(errc::invalid_argument, [] { door::builder().inactivity({32768s, 0s}).open(); });
    expect(errc::invalid_argument, [] { door::builder().inactivity({1s, 2s}).open(); });
    expect(errc::invalid_argument, [] { door::builder().drop_file("a\0b"sv).open(); });
    for (auto mode : {"none", "rx", "tx", "BOTH"}) {
        const char* args[] = {"test", "--telnet-binary", mode, "--time", "0", "--node", "65535"};
        door::builder().parse_args(7, args);
    }
    const char* args[] = {"test", "-d", "invalid", "--local", "--silent", "-n", "0",
                          "-t", "4", "--telnet-binary", "RX", "--username", "Grace Hopper",
                          "--bbs-name", "Café BBS", "--location", "New York", "--security", "65535",
                          "--columns", "132", "--rows", "43",
                          "--graphics", "off", "--time-left", "20", "--cp437-utf8"};
    std::string program;
    for (int i = 0; i < 39; ++i)
        program += "é";
    auto d = door::builder().program(program, "v☃").errors(encoding_errors::replace)
#ifdef ODPLAT_NIX
        .set(fields::disable, feature::info_file | feature::name_prompt | feature::sighup)
#endif
        .node(12).max_time(3min).inactivity({200s, 17s}).text_encoding(encoding::cp437)
        .telnet_binary_fallback(telnet_binary::both).parse_args(std::size(args), args).open();
    auto* c = od_control_get();
    CHECK(c->od_prog_name == std::string(39, '\x82'));
    CHECK(c->od_prog_version == "v?"sv);
    CHECK(c->od_silent_mode && c->info_path[0] == 0);
    CHECK(d.system().node == 0);
    CHECK(d.user().name == "Grace Hopper" && d.user().location == "New York");
    CHECK(d.user().security == 65535 && d.system().name == "Café BBS");
    CHECK(!d.terminal().ansi && !d.terminal().rip && !c->user_avatar && c->od_cp437_to_utf8_out);
    CHECK(c->od_maxtime_deduction == 16);
    CHECK(!d.user().display_name().empty());
    CHECK(d.geometry().row_source == size_source::supplied && d.geometry().rows == 43);
    CHECK(d.terminal().fits(132, 43) && !d.terminal().fits(132, 44));
    CHECK(d.terminal().columns == 132 && d.terminal().rows == 43);
#ifdef ODPLAT_NIX
    CHECK(c->od_disable & DIS_SIGHUP);
    door::notify_hangup();
#endif
    CHECK(d.connection() == connection::local);
    CHECK(d.time_remaining() == time_balance(4min));
    CHECK(d.inactivity() == (inactivity_policy{200s, 17s}));
    d.set_inactivity({});
    CHECK(d.inactivity() == inactivity_policy{});
    d.set_inactivity({32767s, 0s});
    expect(errc::invalid_argument, [&] { d.set_inactivity({-1s, 0s}); });
    expect(errc::invalid_argument, [&] { d.set_inactivity({20s, -1s}); });
    expect(errc::invalid_argument, [&] { d.set_inactivity({5s, 6s}); });
    CHECK(d.inactivity().timeout == 32767s);
    for (auto duration : {-1min, 32766min, 32767min, std::chrono::minutes::max()})
        expect(errc::invalid_argument, [&] { d.set_time_remaining(duration); });
    d.set_time_remaining(6min);
    CHECK(d.time_remaining() == time_balance(6min));
    c->user_timelimit = -1;
    c->user_name[0] = c->user_handle[0] = 0;
    CHECK(!d.user().id);
    CHECK(d.time_remaining() == time_balance(0min));
    d.finish();
    expect(errc::session_ended, [&] { d.user(); });
}

int main(int argc, char** argv)
{
    static_assert(opendoors::api_revision == OD_API_REVISION && OD_API_REVISION >= 7);
    static_assert(std::is_same_v<decltype(std::declval<const drop_record&&>().name()), std::string>);
    static_assert(std::is_same_v<decltype(std::declval<drop_record&&>().id()), std::string>);
    CHECK(od_local_stdio_compatible(nullptr, TRUE));
    CHECK(argc == 2);
    std::string_view scenario(argv[1]);
    auto cfg = door::builder().silent().node(5);
    if (scenario == "config") {
        configuration();
    } else if (scenario == "run_from") {
        CHECK(!door::writeback_info());
        auto record = drop_record::detect("door.sys");
        for (int source : {0, 1, 2}) {
            try {
                auto test = cfg;
                if (source == 0) test.open_from(record);
                else if (source == 1) test.set(fields::info_path, "door.sys").open();
                else test.drop_file("door.sys").open();
                CHECK(false);
            } catch (const drop_error& e) {
                CHECK(e.kind() == drop_issue::invalid);
                CHECK(std::filesystem::path(e.path()).filename() == "SYSINFO.DAT");
            }
        }
        std::filesystem::remove("SYSINFO.DAT");
        static_assert(std::is_copy_assignable_v<drop_record>);
        static_assert(std::is_nothrow_move_assignable_v<drop_record>);
        static_assert(!std::is_assignable_v<decltype(record.name()), std::string>);
        std::optional<drop_record> saved;
        saved = record;
        record = std::move(*saved);
        auto method = record.transport();
        static_assert(!std::is_assignable_v<decltype(record.connection()), std::string>);
        CHECK(record.transport() == method && !record.handle());
        auto name = cfg.run_from(record, [&](door& d) {
            auto info = d.launch_info();
            CHECK(info.format == record.format() && info.source_number == record.number() && !info.has_source_key);
            return d.user().name;
        });
        CHECK(name == "Fixture Caller");
        auto outcome = door::writeback_info();
        CHECK(outcome && outcome->issue == writeback_issue::none);
        CHECK(!outcome->code && !outcome->system_error && outcome->path.empty());
        CHECK(od_get_exit_info());
    } else if (scenario == "run_from_failure") {
        auto record = drop_record::detect("door.sys");
        try {
            cfg.run_from(record, [](door&) {
                std::filesystem::remove("door.sys");
                std::filesystem::create_directory("door.sys");
                throw 23;
            });
            CHECK(false);
        } catch (const cleanup_error& e) {
            try { std::rethrow_exception(e.application()); }
            catch (int n) { CHECK(n == 23); }
            auto failure = expect(errc::native, [&] { std::rethrow_exception(e.cleanup()); });
            CHECK(failure.native_code() == ERR_FILEOPEN);
        }
    } else if (scenario == "cleanup" || scenario == "double_failure") {
        try {
            cfg.drop_file("door.sys").run([&](door&) {
                std::filesystem::remove("door.sys");
                std::filesystem::create_directory("door.sys");
                if (scenario == "double_failure")
                    throw 17;
            });
            CHECK(false);
        } catch (const cleanup_error& e) {
            CHECK(scenario == "double_failure");
            try { std::rethrow_exception(e.application()); }
            catch (int n) { CHECK(n == 17); }
            auto failure = expect(errc::native, [&] { std::rethrow_exception(e.cleanup()); });
            CHECK(failure.native_code() == ERR_FILEOPEN);
        } catch (const error& e) {
            CHECK(scenario == "cleanup");
            CHECK(e.native_code() == ERR_FILEOPEN && e.operation() == "shutdown");
        }
    } else {
        if (scenario == "node_zero") {
            cfg.node(0).drop_file("door32.sys");
        } else if (scenario == "door32") {
            const char* args[] = {"test", "-l", "--drop", "door32.sys", "--graphics", "off", "--security", "0",
                                  "--columns", "100", "--rows", "40", "--node", "6", "--time-left", "12"};
            launch_overrides policy;
            policy.security = 18;
            policy.columns = 120;
            policy.graphics = graphics_mode::avatar;
            cfg.overrides(policy).parse_args(std::size(args), args);
        } else if (scenario == "bbsdev") {
            auto path = std::string(100, 'p') + "/BBSDEV.DRP";
            const char* args[] = {"test", "--drop", path.c_str()};
            cfg.set(fields::info_path, std::string(160, 'q'));
            cfg.parse_args(std::size(args), args);
        } else if (scenario == "gap") {
            cfg.drop_file("door.sys").max_time(45min);
        } else {
            cfg.drop_file("ignored.sys");
            if (scenario == "deadline")
                cfg.max_time(2min);
        }
        auto d = cfg.open();
        auto user = d.user();
        auto system = d.system();
        auto term = d.terminal();
        CHECK(term.ansi);
        if (scenario == "node_zero") {
            CHECK(system.node == 0 && d.connection() == connection::local);
            CHECK(user.name == "Fixture Caller");
        } else if (scenario == "door32") {
            CHECK(term.columns == 120 && term.rows == 40);
            CHECK(term.ansi && !term.rip && d.get(fields::user_avatar));
            CHECK(user.name == "Fixture Caller" && user.alias == "Fixture Alias");
            CHECK(user.id == "17:Fixture Caller" && user.security == 18);
            CHECK(system.node == 6 && d.time_remaining() == time_balance(12min));
            d.set_time_remaining(11min);
        } else if (scenario == "gap") {
            CHECK(user.location == "Café" && user.security == 42);
            CHECK(term.rows == 30 && d.time_remaining() == time_balance(45min));
            d.set_time_remaining(40min);
        } else if (scenario == "doordrop") {
            CHECK(d.get(fields::info_type) == drop_format::doordrop);
            CHECK(user.name == "Renée" && user.alias == "猫");
            CHECK(user.id == "Case-42" && user.security == 42 && system.name == "Café");
        } else {
            CHECK(scenario == "bbsdev" || scenario == "deadline");
            if (scenario == "bbsdev")
                CHECK(d.get(fields::info_path) == std::string(100, 'p') + "/BBSDEV.DRP");
            CHECK(d.get(fields::user_name) == "Renée");
            d.set(fields::user_net_credit, 11u);
            d.set(fields::account_credit, 4000000000u);
            CHECK(d.get(fields::user_net_credit) == 11u);
            CHECK(d.get(fields::account_credit) == 4000000000u);
            d.set(fields::before_chat, "Café");
            CHECK(d.get(fields::before_chat) == "Café");
            CHECK(std::string_view(od_control_get()->od_before_chat) == "Caf\x82");
            CHECK(user.name == "Renée" && user.alias == user.name && user.name_bytes == user.name);
            CHECK(user.id == "🔑:42" && user.security == 65535);
            CHECK(system.name == "The Café" && system.sysop == "Jörg" && system.node == 7);
            CHECK(term.columns == 100 && term.rows == 33 && term.charset == encoding::cp437);
            if (scenario == "deadline") {
                CHECK(d.time_remaining() == time_balance(2min));
                d.set_time_remaining(2min);
            } else {
                CHECK(std::holds_alternative<at_maximum>(d.time_remaining()));
                d.set_time_remaining(5min);
            }
        }
        d.finish();
        CHECK(user.id && !user.name.empty());
    }
    std::cout << "completed\n";
}
