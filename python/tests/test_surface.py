"""Keep the Python contract tied to executable examples and owner tests."""
import unittest

import opendoors

# Rust's backend disposition table in rust/contract.tsv owns the C mapping.
# Each group names an installed-wheel test and the operations it exercises.
OWNERS = {
    "Sessions.test_exit_snapshot": "exit_info writeback_info set_silent set_door_time_limit set_door_deadline "
                                   "time_budget set_door_messages clear_door_deadline",
    "Sessions.test_application_args": "from_namespace",
    "Sessions.test_local": "from_args user println poll",
    "Sessions.test_thread": "close hangup notify_hangup",
    "Sessions.test_cursor_resize": "try_set_cursor",
    "Sessions.test_geometry": "geometry physical_size screen_generation",
    "Sessions.test_data": "launch_info system terminal connection time_remaining inactivity",
    "Sessions.test_screen": "cell clear_line clear_screen cursor draw_box print scroll "
                            "set_attribute set_color set_cursor write_emulated write_encoded",
    "Sessions.test_wait": "poll_input key_pending clear_input read_event read_key reset_inactivity sleep",
    "Sessions.test_line": "read_line answer read_line_with read_cp437 read_char read_int pause select select_page",
    "Sessions.test_door32": "send_file",
    "Sessions.test_services": "log with_reservation drain_notifications",
    "Sessions.test_profiles": "drop_file_info ansi avatar rip eight_bit encoding line_settings "
                              "local_display_is_tty carrier_detection set_dtr",
    "Sessions.test_settings": "program_info config_file config_keyword custom_line launch_settings "
                              "legacy input_capacity session_policy exit_policy set_feature_enabled "
                              "feature_enabled communications set_disable_dtr_command withheld_time "
                              "last_diagnostic take_diagnostic open_log logging_enabled window_options shutdown",
    "Sessions.test_native_options": "exit_process",
    "Sessions.test_operator": "chat_control chat check_callbacks chat_active operator_keys bind_key "
                              "hotkeys last_hotkey unbind_key set_personality status_line "
                              "request_status_redraw force_status_update status_redraw_pending",
    "Sessions.test_display": "page_chunk finish_page present canvas_capabilities print_batch supports_color supports_cursor prompt set_prompt suppress_prompt page_keys display_style color_name "
                             "parse_color color_markup print_colored attribute repeat write_colored "
                             "read_cells write_cells screen_snapshot_size save_local_screen "
                             "restore_local_screen window file_display send_file_section list_files bitmap",
    "Sessions.test_programs": "split_command_line spawn_freeze_time run_program launch_program "
                              "run_command elapsed request_reservation reservation set_unsolicited_output",
    "Sessions.test_resources": "autodetect",
    "Sessions.test_socket": "read_event_until read_byte_event poll_key_byte read_byte read_key_byte "
                            "last_key_source answer_byte read_line_bytes hotkey_menu edit_field "
                            "edit_multiline popup_menu popup",
    "Doors.test_menu": "menu can_page page_sysop",
    "Doors.test_wire": "save_screen restore_screen write_raw read_raw",
    "Doors.test_binary": "suppress_unsolicited_output telnet_binary",
}


class Surface(unittest.TestCase):
    def test_public_operations(self):
        import test_doors
        import test_session

        known = {"Doors": test_doors.Doors, "Sessions": test_session.Sessions}
        for owner in OWNERS:
            suite, test = owner.split(".")
            self.assertTrue(callable(getattr(known[suite], test)))
        declared = {name for methods in OWNERS.values() for name in methods.split()}
        exposed = {name for name in dir(opendoors.Door) if not name.startswith("_")}
        self.assertEqual(declared, exposed)

    def test_exports(self):
        expected = set("""
            AsyncDoor Bitmap BitmapEvent Canvas CanvasMode CanvasCapabilities Glyph Border ByteEvent Cell ChatControl ChatDecision Color ColorMarkup
            ColorWord CommMethod Communications ConfigKeyword Connection ConsolePersonality
            CustomLine CustomLogin Destination Disconnected DisplayStyle Door DoorError
            DropFileError DropIssue DropFileFormat DropFileInfo DropRecord DropSource DropTransport LaunchInfo InvalidInput EditAction EditedField EditedText Encoding EventStatus
            ExitInfo ExitReason TimeSource TimeBudget exit_info writeback_info WritebackInfo WritebackIssue add_arguments fit_text is_stream_socket ExitLevels EofPolicy ExitPolicy Feature FieldOptions FifoTrigger FileDisplay FlowControl Geometry SizeSource Graphics GraphicsMode
            HEADER_VERSION API_REVISION Selection Inactivity InitializationError InputEvent InputMode InputSource Key
            KeyKind LaunchOverrides LaunchSettings LegacySettings LineSettings ListingColors LocalScreen LocalTerminal LogMessage
            MenuAction MenuResult MissingFile MouseButtons MultilineOptions NativeError
            Notification NotificationKind OperatorKey OperatorKeys OwnershipError PageKeys
            ChoicePage Pager PagePolicy Paging Personality PersonalityContext PersonalityEvent Popup PopupMenu
            PopupResult ProgramInfo Prompt Rect FileLock Reservation SavedScreen Secret SectionNotFound
            SendError SerialOptions SessionEnded SessionPolicy StatusLine SystemInfo TelnetBinary
            TelnetStatus Terminal TimedInput TextFormat TimeExpired TimeRemaining Unsupported USAGE User WindowIcon
            WindowOptions WindowShow WindowStyle split_command_line
        """.split())
        self.assertCountEqual(opendoors.__all__, expected)
        for name in expected:
            self.assertIsNotNone(getattr(opendoors, name))

    def test_operation_help(self):
        missing = [name for name in dir(opendoors.Door) if not name.startswith("_")
                   and not getattr(opendoors.Door, name).__doc__]
        self.assertEqual(missing, [])

    def test_manual(self):
        """Every public door operation and value needs an installed API reference."""
        import ast
        from dataclasses import fields, is_dataclass
        from enum import Enum
        from pathlib import Path
        import re

        root = Path(__file__).resolve().parents[2]
        docs = root / "docs/reference/python"
        nav = (root / "mkdocs.yml").read_text(encoding="utf-8")
        pages = {p.stem[5:] for p in docs.glob("Door-*.md")}
        self.assertEqual(pages, {k for k in dir(opendoors.Door) if not k.startswith("_")})
        for page in docs.glob("*.md"):
            self.assertIn(f"reference/python/{page.name}", nav)
            text = page.read_text(encoding="utf-8")
            if page.stem.startswith("Door"):
                for heading in ("Synopsis", "Description", "Return value", "Errors", "Example", "See also"):
                    self.assertIn("## " + heading, text, page)
            for example in re.findall(r"(?ms)^```python\n(.*?)^```", text.partition("## Description")[2]):
                ast.parse(example, filename=str(page))

        types = (docs / "types.md").read_text(encoding="utf-8")
        sections = dict(re.findall(r"(?ms)^## (\w+)\n(.*?)(?=^## |\Z)", types))
        self.assertEqual(set(sections), set(opendoors.__all__))
        for name, section in sections.items():
            value = getattr(opendoors, name)
            members = []
            if is_dataclass(value):
                members = [f.name for f in fields(value) if not f.name.startswith("_")]
            elif isinstance(value, type) and issubclass(value, Enum):
                members = list(value.__members__)
            elif hasattr(value, "_fields"):
                members = value._fields
            for member in members:
                self.assertRegex(section, rf"\b{member}\b", name)

    def test_backend_coverage(self):
        """Account for the safe API, including members folded into Python syntax."""
        from pathlib import Path
        import inspect
        import re

        root = Path(__file__).resolve().parents[2]
        self.assertIn("invalid_fg", inspect.signature(opendoors.Door.read_int).parameters)
        self.assertIn("discard", inspect.signature(opendoors.Door.read_cp437).parameters)
        self.assertIn("cp437_only", inspect.signature(opendoors.Door.read_char).parameters)
        self.assertIn("controls", inspect.signature(opendoors.Door.read_char).parameters)
        startup = set(opendoors._Startup.__annotations__)
        self.assertTrue({"wildcat_companions", "drop_file_writeback", "initial_rip_clear", "local_stdio", "eof_policy"} <= startup)
        options = startup | set(inspect.signature(opendoors.Door).parameters)
        manual = (root / "docs/reference/python/startup.md").read_text(encoding="utf-8")
        for name in startup:
            self.assertIn(f"`{name}`", manual)
        keywords = {
            "add_personality": "personalities", "color_name": "color_names",
            "config_keyword": "config_keywords", "custom_line": "custom_lines",
            "enable": "features", "disable": "features", "drop_file": "drop", "drop_record": "record",
            "encoding_errors": "errors", "inactivity_timeout": "inactivity",
            "program": "name", "prompt": "prompts", "telnet_binary_fallback": "telnet_binary",
        }
        equivalents = {
            "PersonalityContext.set_status_text": "PersonalityContext.status_text",
            "AsyncDoor.print_literal": "AsyncDoor.print",
            "Door.print_literal": "Door.print",
            "Door.answer_with": "Door.answer",
            "Door.builder": "Door", "Door.finish": "Door.close",
            "Door.with_window": "Door.window", "Door.with_popup": "Door.popup",
            "Door.open_bitmap": "Door.bitmap", "Door.scroll_with": "Door.scroll",
            "Door.poll_event": "Door.read_event", "Door.read_event_timeout": "Door.read_event",
            "Door.read_byte_timeout": "Door.read_byte", "Door.edit_multiline_with": "Door.edit_multiline",
            "Door.edit_field_with_input": "Door.edit_field",
            "Door.edit_multiline_with_input": "Door.edit_multiline",
            "Door.with_unsolicited_output_disabled": "Door.suppress_unsolicited_output",
            "DoorBuilder.args": "Door.from_args", "DoorBuilder.parse_args": "Door.from_args",
            "DoorBuilder.init": "Door.__enter__", "DoorBuilder.run": "Door.__exit__",
            "DoorBuilder.split_command_line": "split_command_line",
            "DoorBuilder.is_stream_socket": "is_stream_socket",
            "Terminal.fit_text_with": "fit_text",
            "Terminal.fit_text": "fit_text",
            "Encoding.encode": "Encoding.encode_text", "Encoding.decode": "Encoding.decode_bytes",
            "Encoding.encode_with": "Encoding.encode_text",
            "LocalTerminal.open": "LocalTerminal",
            "FileLock.acquire": "FileLock", "FileLock.release": "FileLock.close",
            "Reservation.wait_timeout": "Reservation.wait", "Reservation.end": "Door.request_reservation",
            "Bitmap.close": "Door.bitmap", "UserId.as_bytes": "User.id",
            "BitmapMode.new": "Door.bitmap", "BitmapMode.aspect": "Door.bitmap",
            "SuppressedDoor.restore": "Door.suppress_unsolicited_output",
        }
        for page in (root / "docs/reference/rust").glob("*-*.md"):
            owner, method = page.stem.split("-", 1)
            with self.subTest(method=page.stem):
                path = equivalents.get(f"{owner}.{method}")
                if owner == "DropOptions":
                    methods = ("read", "detect", "find") if method == "allow_blank_account" else (method,)
                    for name in methods:
                        self.assertIn("allow_blank_account", inspect.signature(getattr(opendoors.DropRecord, name)).parameters)
                    continue
                if path is None and owner == "DoorBuilder":
                    if method == "hooks":
                        source = (root / "rust/opendoors/src/hooks.rs").read_text()
                        hooks = source.split("pub struct Hooks {")[1].split("\n}")[0]
                        self.assertFalse(set(re.findall(r"pub (\w+):", hooks)) - startup)
                    else:
                        self.assertIn(keywords.get(method, method), options)
                    continue
                if path is None and owner == "Program":
                    self.assertIn({"environment":"env", "arg":"args", "new":"path"}.get(method, method),
                                  inspect.signature(opendoors.Door.run_program).parameters)
                    continue
                if path is None and method == "door":
                    # Context managers leave the original door in scope.
                    self.assertIn(owner, {"Reservation", "Bitmap", "Popup", "SuppressedDoor"})
                    continue
                if path is None and method == "new":
                    path = owner
                if path is None and method.startswith(("set_", "edit_")):
                    attribute = getattr(getattr(opendoors, owner), method, None)
                    if attribute is None:
                        prop = getattr(getattr(opendoors, owner), method.split("_", 1)[1])
                        self.assertIsNotNone(prop.fset)
                        continue
                target = opendoors
                for part in (path or f"{owner}.{method}").split("."):
                    target = getattr(target, part)

    def test_backend_records(self):
        """Check named fields and configuration spellings against the safe library."""
        from dataclasses import fields, is_dataclass
        from pathlib import Path
        import re
        import runpy
        import inspect

        root = Path(__file__).resolve().parents[2]
        declarations = runpy.run_path(str(root / "rust/tools/manual.py"))["declarations"]()
        for name, (_, rows) in declarations.items():
            if name == "DropFields":
                name = "DropRecord"
            record = getattr(opendoors, name, None)
            if record in (opendoors.ConfigKeyword, opendoors.CustomLine):
                words = [match[1] for _, text in rows
                         if (match := re.search(r"Default spelling is `([^`]+)`", text))]
                self.assertEqual(words, [item.default_name() for item in record])
            expected = {label.split(":")[0] for label, _ in rows if re.match(r"\w+: ", label)}
            if not expected or name == "Hooks":
                continue
            if name in {"BitmapMode", "Shutdown"}:
                # Python accepts these small records directly as keyword arguments.
                method = opendoors.Door.bitmap if name == "BitmapMode" else opendoors.Door.shutdown
                actual = set(inspect.signature(method).parameters) - {"self"}
            elif name == "ReadOptions":
                # Prompts accept individual keyword arguments with positive edit semantics.
                actual = set(inspect.signature(opendoors.Door.read_line_with).parameters) - {"self", "capacity"}
                actual.update(inspect.signature(opendoors.Door.read_char).parameters)
                actual.discard("self")
                expected.remove("no_edit")
                expected.add("edit")
                expected.remove("invalid_attribute")
                self.assertIn("invalid_fg", inspect.signature(opendoors.Door.read_int).parameters)
            elif name == "PauseOptions":
                actual = set(inspect.signature(opendoors.Door.pause).parameters) - {"self", "message"}
                self.assertEqual(expected, {"enter_only", "attribute", "inline", "read"})
                expected = {"enter_only", "fg", "bg", "newline", "deadline"}
            elif name == "SendError":
                error = opendoors.SendError(1, b"b")
                actual = set(vars(error))
                # Python chains the original exception as __cause__.
                expected.remove("error")
            elif record is not None and is_dataclass(record):
                actual = {field.name for field in fields(record)}
            else:
                actual = set(record._fields)
            if name == "LaunchOverrides":
                expected.remove("drop_file")
                expected.add("drop")
            # Python carries the Rust EditorInput argument in these options.
            if name in {"FieldOptions", "MultilineOptions"}:
                expected.add("cp437")
            if name == "FieldOptions":
                expected.add("unrestricted")
            if name == "DropRecord":
                expected.add("_saved")
            if name == "User":
                expected.add("name_bytes")
            self.assertEqual(expected, actual, name)

    def test_usage(self):
        """A launcher can display the portable synopsis without exiting."""
        for flag in ("--local", "--drop", "--node", "--time", "--silent", "--telnet-binary",
                     "--username", "--time-left", "--security", "--location", "--graphics",
                     "--bbs-name", "--handle", "--socket", "--cp437-utf8", "--columns", "--rows",
                     "--help"):
            self.assertRegex(opendoors.USAGE, rf"{flag}(?![a-z-])")
