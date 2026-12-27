#include <opendoors.hpp>
#include <cassert>
#include <cstdlib>
#include <iostream>
#include <fstream>

int main(int argc, char** argv)
try {
    using namespace opendoors;
    using namespace std::chrono_literals;
    std::string scenario = std::getenv("CASE");
    if (scenario=="editor") {
        local_terminal t;
        assert((t.size()==std::pair<unsigned,unsigned>{80,24}));
        canvas frame(1,1);
        frame.put(0,0,{U'♔',1,14,213,4});
        assert(t.capabilities(frame, {true,true,false}).indexed);
        t.present(frame,{true,true,false},{4,2});
        auto read = [&]() { for (;;) if (auto k=t.poll()) return *k; };
        assert(read()==key(extended_key::up));
        assert(read()==key(U'é'));
        t.close();
        { local_terminal again; }
        assert(std::cin.get()=='X');
        door::builder().local().silent().open().finish();
        return 0;
    }
    std::optional<file_lock> held, other;
    if (scenario == "lost") {
        using enum lock_mode;
        file_lock(std::filesystem::path(u8"Ω.lck"), shared, 0ms, lock_strategy::native).release();
        try { file_lock("absent/n", exclusive, 0ms, lock_strategy::portable); assert(false); }
        catch (const std::filesystem::filesystem_error& e) { assert(e.path1()=="absent/n" && e.code()); }
        auto lock = file_lock::try_lock(std::filesystem::path(u8"Ω.lck"), shared, lock_strategy::native);
        assert(lock && !file_lock::try_lock(std::filesystem::path(u8"Ω.lck"), exclusive, lock_strategy::native));
        lock = file_lock::try_lock("transfer.lck");
        assert(lock && !file_lock::try_lock("transfer.lck"));
        assert(file_lock::try_lock(std::filesystem::path(u8"Ω.lck"), exclusive, lock_strategy::native));
        lock->release();
        assert(file_lock::try_lock("transfer.lck"));
        assert(file_lock::try_lock("game.lck", shared));
        assert(!file_lock::try_lock("game.lck", exclusive));
        try { (void)file_lock::try_lock("absent/n"); assert(false); }
        catch (const std::filesystem::filesystem_error& e) { assert(e.path1()=="absent/n" && e.code()); }
        file_lock("game.lck", shared, 0ms).release();
        try { file_lock("game.lck", exclusive, 25ms); assert(false); }
        catch (const error& e) { assert(e.code() == errc::timeout); }
        held.emplace("player.lck", exclusive, 0ms);
        other.emplace("scores.lck", exclusive, 0ms);
    }
    if (scenario == "handle") {
        assert(is_stream_socket(std::stoull(argv[argc-1])));
        assert(!is_stream_socket(2));
    }
    launch_overrides overrides;
    if (scenario == "lost")
        overrides.security = 18;
    auto builder = door::builder();
    if (scenario == "application") {
        assert(std::string_view(argv[1]) == "--maintain");
        try {
            builder.parse_args(argc - 1, argv + 1);
        } catch (const error& e) {
            if (e.code() != errc::help_requested) throw;
            std::cout << "--maintain " << launcher_usage << '\n';
            return 0;
        }
        return 1;
    }
    if (scenario == "reject") {
        try {
            builder.parse_args(argc, argv);
        } catch (const error& e) {
            if (e.code() == errc::invalid_argument) return 2;
            throw;
        }
        return 0;
    }
    if (scenario == "registry") builder.registry("nodes.syn");
    if (scenario == "native") {
        assert(split_command_line("-MAXTIME \"two words\"") ==
               (std::vector<std::string>{"", "-MAXTIME", "\"two", "words\""}));
        builder.native_command_line("-MAXTIME 6");
    }
    if (scenario == "config") builder.configuration("door.cfg");
    std::string policy = std::getenv("OD_TEST_POLICY");
    if (policy == "primary") builder.set(fields::disable, disabled_features(feature::wildcat));
    if (policy.starts_with("readonly"))
        builder.set(fields::disable, disabled_features(feature::writeback) | feature::rip_clear);
    if (policy == "local-eof")
        builder.set(fields::disable, disabled_features(feature::remote_stdio) | feature::writeback | eof_policy::disconnect);
    else if (policy == "local-stream")
        builder.set(fields::disable, disabled_features(feature::remote_stdio) | feature::writeback);
    else if (scenario == "stdio") builder.port(0);
    std::string chat_events;
    if (scenario == "chat") {
        hooks h;
        h.set_chat_filter([&] {
            chat_events += "start";
            return false;
        });
        h.after_chat = [&] { chat_events += "end"; };
        builder.callbacks(h);
    }
    builder.parse_args(argc, argv).overrides(overrides);
    std::optional<drop_record> source;
    if (scenario == "identity" || scenario == "bbsdev" || scenario == "doordrop") {
        const char* path = argv[3];
        try { (void)drop_record::detect(path, drop_format::dorinfo); assert(false); }
        catch (const error& e) { assert(e.code() == errc::invalid_argument); }
        if (scenario == "identity") {
            auto blank = drop_record::read("blank.dat", drop_format::door32, {.allow_blank_account = true});
            assert(blank.id().empty() && blank.source().number.empty());
            assert(blank.endpoint() == "\xc3\xa9" && blank.source().endpoint == blank.endpoint());
            try { (void)drop_record::detect("."); assert(false); }
            catch (const error& e) { assert(e.operation().find("ambiguous") != std::string_view::npos); }
            try { (void)drop_record::find(".", {drop_format::bbsdev, drop_format::door32}); assert(false); }
            catch (const drop_error& e) { assert(e.kind() == drop_issue::invalid); }
            try { (void)drop_record::detect("."); assert(false); }
            catch (const drop_error& e) { assert(e.kind() == drop_issue::ambiguous); }
            source.emplace(drop_record::find(".", {drop_format::dorinfo, drop_format::door32, drop_format::bbsdev}));
            assert(source->path().ends_with("door32.sys"));
        } else {
            source.emplace(drop_record::read("caller.data", scenario == "bbsdev" ? drop_format::bbsdev : drop_format::doordrop));
            assert(!std::remove("caller.data"));
        }
        auto& record = *source;
        assert(record.node() == "7");
        if (scenario == "identity") {
            assert(record.format() == drop_format::door32 && record.charset() == encoding::cp437);
            assert(record.name() == "RealDeuce" && record.alias() == "MixedCASE");
            assert(record.number() == "65553" && record.connection() == "telnet");
        } else if (scenario == "bbsdev") {
            assert(record.name() == "Caller with original UTF-8 spelling beyond 36 bytes 🔑");
            assert(record.id() == "🔑:7" && record.charset() == encoding::utf8);
        } else assert(record.id() == "ID-7");
        assert(!std::remove(path));
        auto original_name = record.name();
        static_assert(!std::is_assignable_v<decltype((record.name())), std::string>);
        auto saved = record.source();
        if (scenario == "identity")
            assert(record.transport() == drop_transport::telnet && record.handle() == 0 && record.baud_rate() == 38400);
        assert(saved.name == original_name && saved.security == "42" && saved.ansi == true);
        if (scenario == "identity") assert(saved.baud == "38400" && !saved.local_display);
        else if (scenario == "bbsdev") assert(saved.local_display == false && !saved.baud && saved.rows == "25");
        else assert(saved.seconds == "115" && !saved.rows);
    }
    if (scenario == "dorinfo" || scenario == "gap") {
        bool dor = scenario == "dorinfo";
        auto& r = source.emplace(drop_record::detect(argv[3], dor ? drop_format::dorinfo : drop_format::gap));
        assert(r.node() == (dor ? "10" : "7") && r.name() == (dor ? "CaLLeR" : "Caller"));
        if (dor) assert(!std::remove(argv[3]));
    }
    auto d = source ? builder.open_from(*source) : builder.open();
    source.reset();
    assert(!d.exit_info() && d.get(fields::silent_mode));
    assert(!!d.get(fields::use_socket) == (scenario != "notify" && scenario != "stdio" && scenario != "handle"));
    d.set_silent(false);
    assert(!d.get(fields::silent_mode));
    d.set_silent(true);
    assert(d.get(fields::silent_mode));
    auto u = d.user();
    auto s = d.system();
    auto t = d.terminal();
    std::cerr << "@open " << u.name << '|' << u.location << '|' << s.name << '|'
              << u.security << '|' << s.node << '|' << t.columns << '|' << t.rows << '|'
              << t.ansi << !!d.get(fields::user_avatar) << t.rip << '|'
              << std::get<std::chrono::minutes>(d.time_remaining()).count() << '\n';
    if (scenario == "registry") {
        auto pending = d.request_reservation("Players");
        assert(!pending.wait_until(0ms));
        pending.release();
        try {
            auto ticket = d.reserve("Players", 0ms);
            return 3;
        } catch (const error& e) {
            if (e.code() != errc::timeout) throw;
        }
    }
    if (scenario == "lines") assert(!d.read_event_until(d.elapsed()));
    if (scenario == "identity") {
        using namespace std::literals;
        assert(fit_text("Rene\u0301e李", 6, '?') == "Renée?");
        assert(fit_text("Rene\u0301e", 5) == "Renée");
        assert(fit_text(" \033R\0enée\177🔑! "sv, 5) == "Renée");
        assert(u.display_name() == "Mixedcase");
        assert(t.fits(80, 23) && !t.fits(80, 24));
        std::cerr << "@identity " << u.id.value() << '|' << u.name_bytes << '|' << u.alias << '\n';
        auto info = d.launch_info();
        assert(info.format == drop_format::door32 && !info.local && info.source_number == "65553" && !info.has_source_key && info.source_id == info.source_number);
        assert(d.get(fields::info_type) == drop_format::door32);
        d.set(fields::key_moretime, 0);
        d.set(fields::key_lesstime, 0);
        assert(!d.get(fields::key_moretime) && !d.get(fields::key_lesstime));
    }
    if (scenario == "bbsdev") {
        auto gen=d.screen_generation();
        assert(!d.physical_size());
        d.poll();
        assert(d.screen_generation()==gen);
        std::cerr << "@key " << u.id.value() << '\n';
        std::string_view frame = "雪";
        assert(d.write_raw(std::as_bytes(std::span(frame)), 1s) == frame.size());
        assert(d.screen_generation().first==gen.first && d.screen_generation().second!=gen.second);
    }
    if (scenario == "plain") {
        try {
            d.set_color(color::yellow, color::black);
            return 4;
        } catch (const error& e) {
            if (e.code() != errc::unsupported) throw;
        }
    }
    if (scenario == "gap") d.set_color(color::yellow, color::black);
    if (scenario == "legacy") {
        assert(d.get(fields::info_path) == std::getenv("EXPECT_PATH"));
        assert(d.connection() == connection::connected);
        door::notify_hangup();
        assert(d.connection() == connection::connected);
        assert(d.set_unsolicited_output(false));
        assert(!d.set_unsolicited_output(false));
        d.reset_inactivity();
        d.sleep(1ms);
    }
    if (scenario == "stdio") {
        assert(!d.local_display_is_tty() && !d.autodetect().ansi);
    }
    if (scenario == "telnet") {
        auto info = d.telnet_status();
        assert(info && info->mode == telnet_binary::both && !info->reported);
        std::string_view frame = "\r\xff";
        assert(d.write_raw(std::as_bytes(std::span(frame)), 1s) == 2);
    }
    if (scenario == "events") {
        try {
            d.set_dtr(true);
            assert(false);
        } catch (const error& e) {
            assert(e.native_code() == ERR_GENERALFAILURE);
        }
        for (bool enabled : {false, true}) {
            d.set_eight_bit(enabled);
            assert(d.eight_bit() == enabled);
        }
        d.clear_input();
        assert(!d.key_pending());
    }
    if (scenario == "services") {
        d.open_log("session.log");
        d.log("Vote recorded 100%");
        d.run_command("printf audit > child.txt; exit 3");
        assert(d.spawn("/bin/sh", {"sh", "-c", "exit $RESULT"}, std::vector<std::string>{"RESULT=7"}) == 7);
    }
    if (scenario == "menu") {
        d.send_file("banner");
        d.send_file_section("parts.asc", "TWO");
        d.list_files("FILES.BBS");
    }
    if (scenario == "operator") {
        auto unsupported = [](auto op) {
            try { op(); assert(false); }
            catch (const error& e) { assert(e.code() == errc::unsupported); }
        };
        unsupported([&] { auto bitmap = d.open_bitmap({32, 24, 2}); });
        unsupported([&] { d.set_personality("STANDARD"); });
        unsupported([&] { d.set_status_line(status_line::normal); });
    }
    if (scenario == "bitmap") {
        d.set_silent(false);
    }
    if (scenario == "geometry" || scenario == "identity") {
        auto g = d.geometry();
        assert(g.fits(g.columns, g.rows) && !g.fits(0, 1));
        static_assert(OD_API_REVISION >= 8);
        constexpr canvas_origin corner{.column=4, .row=2};
        static_assert(corner.column == 4);
        bool supplied = scenario == "geometry";
        assert(g.columns == (supplied ? 100 : 80) && g.rows == (supplied ? 23 : 25));
        assert(g.page_length == 23 && g.row_source == (supplied ? size_source::supplied : size_source::assumed));
        assert(g.column_source == g.row_source && g.page_source == g.row_source);
    }
    d.print("Renée `%> ");
    if (scenario.starts_with("page-")) {
        std::string_view text = "A\r\nB\nC\r\nD\rE\n\fF\r";
        for (std::size_t i = 0; i <= text.size(); ++i) {
            pager p{};
            for (auto chunk : {text.substr(0,i),std::string_view{},text.substr(i)})
                assert(d.page_chunk(p, chunk) == chunk.size());
            d.finish_page(p);
            d.finish_page(p);
        }
    }
    if (scenario == "pager") {
        pager page{2,1};
        std::ifstream file("ref.txt", std::ios::binary);
        std::string data{std::istreambuf_iterator<char>(file), {}};
        std::string_view rest(data);
        assert(d.page_chunk(page,"A\r")==2);
        while (!rest.empty()) {
            auto n=d.page_chunk(page,rest);
            if (!n) {
                auto k=d.pause("More?");
                if (k=='q') break;
                if (k=='=') page.rows=0;
                page.lines=0;
            }
            rest.remove_prefix(n);
        }
        assert(rest.empty() && !page.rows);
        page=pager{1};
        assert(d.page_chunk(page,"E\nskip")==2);
        assert(d.pause("End?")=='q');
    }
    if (scenario == "on-demand") {
        choice_page page{65536,65539,2,4,2,"< ","> ","Q"};
        std::string_view labels[]{"A","B","C"};
        d.set_attribute(7);
        for (;;) {
            auto items = page.first==65536 ? std::span(labels).first(2) : std::span(labels).last(1);
            auto result = d.select_page(items,page);
            assert(result);
            page.first = result->first;
            if (result->second) break;
        }
        assert(page.first==65538 && !d.select_page(std::span(labels).last(1),page));
    }
    if (scenario == "choices") {
        std::string_view items[]{"One","Two","Three"};
        assert(d.pause("Any?") == 0);
        assert(d.pause("Enter?", true) == 13);
        assert(d.select(items, 2) == 2);
        assert(!d.select(std::span(items).first(1), 1));
    }
    if (scenario == "frame") {
        while (!d.key_pending()) d.sleep(1ms);
        assert(!d.poll_input());
        d.print("!");
        for (int i = 0; i < 10; ++i) { d.sleep(10ms); d.poll(); }
        auto e = d.poll_input();
        assert(e && e->event.value == key(extended_key::up));
        assert(e->arrival + 30ms <= d.elapsed());
        assert(d.poll_input()->event.value == key(U'🔑'));
        for (int i = 0; i < 30; ++i) { d.sleep(10ms); d.poll(); }
        d.print("?");
        for (int i = 0; i < 10; ++i) { d.sleep(10ms); d.poll(); }
        for (auto c : std::u32string_view(U"\x1b[A"))
            assert(d.poll_input().value().event.value == key(c));
        try { (void)d.poll_input(); assert(false); }
        catch (const error& ex) { assert(ex.code() == errc::encoding); }
        e = d.poll_input();
        assert(e && e->event.value == key(U'X') && e->arrival >= 250ms);
    }
    if (scenario == "canvas") {
        canvas c(3,1);
        auto remote=destination::remote;
        canvas_mode mode{true,true,true};
        auto caps=d.capabilities(c,remote,mode);
        assert(caps.unicode && caps.indexed && caps.wide && !caps.bmp_only);
        c.put(0,0,{U'é',1,14,213,4});
        c.put(1,0,{U'丁',2,14,213,4});
        d.present(c,remote,mode);
        d.present(c,remote,mode);
        d.present(c,remote,mode,{40,12});
        d.present(c,remote,mode,{40,12});
        d.present(c,remote,mode,{98,39});
        d.present(c,remote,mode,{65535,65535});
        d.present(c,remote,mode);
        c.put(1,0,{U'X',1,14,213,4});
        d.present(c,remote,mode);
        c.put(0,0,{160,1,14,213,4});
        d.present(c,remote);
        c.invalidate(destination::local);
        d.present(c,remote);
        c.invalidate(remote);
        d.present(c,remote);
        d.print("!");
        d.present(c,remote);
    }
    if (scenario == "batch" || scenario == "batch-plain") {
        if (d.supports_color()) d.set_attribute(7);
        d.print("|");
        literal_run runs[]={{"A",4},{"%",4},{"B",2}};
        for (auto& r : runs) d.print_literal(r.text, color(r.attribute));
        d.print("!|");
        d.print_batch(runs);
        d.print("!");
    }
    if (scenario == "literal" || scenario == "fallback") {
        bool graphics = scenario == "literal";
        assert(d.supports_color() == graphics && d.supports_cursor() == graphics);
        if (graphics) d.set_attribute(14);
        d.print_literal("\140red\140%é", color::red);
        assert(d.pause("Go?",false,{},false,4)==U'x');
        d.print("!");
    }
    if (scenario == "integer") {
        assert(d.read_int(5, 20, {}, "!", {}, 14) == 18);
        assert(d.read_int(5, 20, 11) == 11);
        assert(d.read_int(INT32_MIN, 0) == INT32_MIN);
    }
    if (scenario.ends_with("-warning")) {
        d.set_door_messages("[warn]");
        d.set_door_time_limit(10s, 9s);
        read_options o;
        o.echo = scenario != "silent-warning";
        if (scenario == "mask-warning") o.mask = '*';
        assert(d.read_cp437(2, o, line_policy::discard) == "aX");
        assert(d.read_char({}, char_policy::controls) == 8);
        assert(d.read_char({}, char_policy::controls) == 5);
    }
    if (scenario == "prompt") {
        read_options o;
        o.deadline = 0ms;
        try { d.read_line_with(8, o); assert(false); }
        catch (const error& e) { assert(e.code() == errc::timeout); }
        o.deadline.reset();
        assert(d.read_line_with(8, o) == "pasS");
        d.print("|");
        o.echo = true; o.mask = '*';
        assert(d.read_cp437(8, o) == "\x82");
        o = {};
        assert(d.read_line_with(4, o) == "🔑");
        o.echo = o.newline = true;
        assert(d.answer_with("PQ", 'P', o) == 'P');
        assert(d.read_char() == U'🔑');
        o = {}; o.echo = true;
        assert(d.read_char(o, char_policy::cp437) == U'é');
        assert(d.read_char({}, char_policy::cp437_controls) == 8);
        assert(d.read_char() == U'a');
        assert(d.answer_with("PQ") == 'Q');
        o = {}; o.cancel = 3;
        assert(!d.read_line_with(8, o));
        for(auto key : {U'\r', U'\U0001f511'}) {
            o.cancel = key;
            assert(!d.read_line_with(8, o));
        }
    }
    if (scenario == "bitmap") {
        auto bitmap = d.open_bitmap({32, 24, 2});
        std::array<unsigned char, 32 * 24> pixels{1};
        std::array colors{rgb{0, 0, 0}, rgb{255, 255, 255}};
        bitmap.present(pixels, colors);
        bitmap.pointer_visible(false);
        bitmap.pointer_visible(true);
        (void)bitmap.wait(0ms);
    }
    if (scenario == "chat") {
        d.set(fields::okaytopage, paging::disabled);
        assert(!d.can_page());
        d.set(fields::okaytopage, paging::hours);
        d.set(fields::pageendmin, d.get(fields::pagestartmin));
        assert(d.can_page());
        d.page_sysop();
        d.chat();
        assert(chat_events == "startend" && !d.get(fields::chat_active));
    }
    if (scenario == "menu") {
        assert(d.menu_bytes("menu.asc", "Q") == 'Q');
        assert(d.popup_menu({0, 0}, "", "^Alpha|^Beta") == popup_result{std::size_t{1}});
    }
    if (scenario == "screen") {
        d.clear_screen();
        auto local = d.save_local_screen();
        d.restore_local_screen(local);
        assert(!d.try_set_cursor(40, 0));
        assert(d.try_set_cursor(1, 0));
        d.print("AB");
        assert(d.cursor() == (position{1, 2}));
        auto cells = d.read_cells({0, 1, 1, 1});
        d.scroll({0, 0, 4, 3}, 1);
        assert(d.cell(0, 0).character == 'A');
        {
            auto w = d.open_window({0, 0, 15, 6}, "Box");
            assert(d.cell(0, 0).character != 'A');
        }
        assert(d.cell(0, 0).character == 'A');
        d.draw_box({1, 4, 9, 9});
        d.write_cells({90, 30, 91, 30}, cells);
        assert(d.screen_snapshot_size() > 4004);
        auto screen = d.save_screen();
        d.set_cursor(30, 90);
        d.clear_line();
        assert(d.cell(30, 90).character == ' ');
        d.restore_screen(screen);
        auto restored = d.read_cells({90, 30, 91, 30});
        assert(restored.size() == cells.size());
        for (std::size_t i = 0; i < cells.size(); ++i) {
            assert(restored[i].character == cells[i].character);
            assert(restored[i].attribute == cells[i].attribute);
        }
    }
    if (scenario == "render") {
        auto cp = from_utf8("é雪", encoding::cp437, encoding_errors::replace);
        assert(cp == "\x82?" && to_utf8(cp, encoding::cp437) == "é?");
        assert(d.parse_color("bright red on blue") == 0x1c);
        d.clear_screen();
        d.print_markup("`bright red on blue`100%");
        d.repeat(U'é', 2);
        d.put_byte('X');
        assert(d.cell(0, 3).character == U'%' && d.cell(0, 3).attribute == 0x1c);
        assert(d.cell(0, 4).character == U'é' && d.cell(0, 6).character == U'X');
        d.write_emulated("\x1b[3;");
        d.emulate_byte('2');
        d.write_emulated("HYZ");
        assert(d.cell(2, 1).character == U'Y' && d.cell(2, 2).character == U'Z');
    }
    if (scenario == "edit") {
        auto result = d.edit_field({2, 0}, "??????", "old",
            {.highlight = 14, .blank = '*', .password = true, .cancel = true});
        assert(result.action == edit_action::cancelled && result.text == "old");
        assert(d.edit_multiline("", {.capacity = 128}) == "Yo");
    }
    if (scenario == "events") {
        auto e = d.read_event_for(1s);
        assert(e && e->source == origin::remote && e->value == key(U'🔑'));
        assert(d.read_key() == key(extended_key::up));
        std::byte b{1};
        assert(d.read_raw(std::span(&b, 1), 1s) == 1 && b == std::byte{0});
    }
    if (scenario == "legacy") assert(!d.set_unsolicited_output(true));
    if (scenario == "notify") {
        assert(d.connection() == connection::connected);
        std::cerr << "@answer " << d.answer("PQ") << '\n';
        door::notify_hangup();
    }
    if (scenario == "deadline") {
        d.set_door_messages({}, "Done!");
        try { d.set_door_deadline(0ms); return 5; }
        catch (const error& e) { if (e.code() != errc::session_ended) throw; }
    } else if (scenario == "limit" || scenario == "hostcut") {
        bool limit = scenario == "limit";
        d.set_door_time_limit(10s);
        d.clear_door_deadline();
        assert(d.time_budget().source == (limit ? time_source::startup : time_source::host));
        if (!policy.empty()) {
            d.set_door_messages("5% left", "Out!");
            d.set_door_deadline(d.elapsed() + 2s, 1s);
        } else d.set_door_time_limit(limit ? 2s : 10s, 1s);
        auto budget = d.time_budget();
        assert(budget.sampled_at <= d.elapsed());
        assert(budget.source == (limit ? time_source::door : time_source::host));
        assert(budget.remaining == (limit ? 2s : 1s));
        assert(std::get<std::chrono::minutes>(d.time_remaining()) == (limit ? 20min : 1min));
        if (limit) d.set_time_remaining(15min);
        try {
            d.page_sysop();
            return 5;
        } catch (const error& e) {
            if (e.code() != errc::session_ended) throw;
        }
    } else if (scenario == "idle" || scenario == "expired") {
        assert(d.set_unsolicited_output(false));
        if (scenario == "idle") {
            d.set_inactivity({1s, 0s});
            d.reset_inactivity();
        } else {
            d.set_time_remaining(0min);
        }
        try {
            d.read_key();
            return 5;
        } catch (const error& e) {
            if (e.code() != errc::session_ended) throw;
        }
    } else if (scenario == "poll-close") {
        unsigned count = 0;
        try {
            for (;;) {
                if (auto input = d.poll_input()) {
                    assert(count < 2 && input->event.value == key(count ? U'\x1b' : U'x'));
                    ++count;
                }
            }
        } catch (const error& e) {
            if (e.code() != errc::session_ended) throw;
        }
        assert(count == 2);
    } else if (scenario == "lost" || scenario == "notify" || policy == "local-eof") {
        try {
            for (;;) d.poll();
        } catch (const error& e) {
            if (e.code() != errc::session_ended) throw;
        }
        try {
            d.set_silent(false);
            return 2;
        } catch (const error& e) {
            if (e.code() != errc::session_ended) throw;
        }
    } else {
        if (scenario == "lines")
            std::cerr << "@lines " << d.read_line(3) << '|' << d.read_line(3) << '|'
                      << d.read_line(3) << '\n';
        if (scenario == "lf") std::cerr << "@lf " << d.read_line(3) << '\n';
        std::cerr << "@answer " << d.answer("PQ") << '\n';
        if (scenario == "telnet") {
            auto info = d.telnet_status();
            assert(info && info->mode == telnet_binary::receive && info->reported);
        }
        if (scenario == "registry") d.reserve("Players", 0ms).release();
        if (scenario == "gap") d.set_time_remaining(15min);
    }
    d.finish();
    assert(door::writeback_info()->code == 0);
    auto x = door::exit_info().value();
    if (held) {
        try { file_lock("player.lck", lock_mode::shared, 0ms); assert(false); }
        catch (const error& e) { assert(e.code() == errc::timeout); }
        file_lock("game.lck", lock_mode::exclusive, 250ms).release();
        held->release();
        other->release();
    }
    std::cerr << "@exit " << int(x.reason) << '|' << x.errorlevel << '|' << x.hangup
              << '|' << x.minutes_remaining << '|' << x.ansi << x.rip << '\n';
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
