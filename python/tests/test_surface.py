"""Keep the Python contract tied to executable examples and owner tests."""
import unittest

import opendoors

# Rust's backend disposition table in rust/contract.tsv owns the C mapping.
# Each group names an installed-wheel test and the operations it exercises.
OWNERS = {
    "Sessions.test_local": "from_args user println poll",
    "Sessions.test_thread": "close hangup",
    "Sessions.test_data": "system terminal connection time_remaining inactivity",
    "Sessions.test_screen": "cell clear_line clear_screen cursor draw_box print scroll "
                            "set_attribute set_color set_cursor write_emulated write_encoded",
    "Sessions.test_wait": "key_pending clear_input read_event read_key reset_inactivity sleep",
    "Sessions.test_line": "read_line answer",
    "Sessions.test_door32": "send_file",
    "Sessions.test_services": "log with_reservation drain_notifications",
    "Doors.test_menu": "menu page_sysop",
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
            Door DoorError OwnershipError InitializationError SessionEnded
            Disconnected TimeExpired Unsupported NativeError SendError SavedScreen
            User Encoding TelnetBinary SystemInfo Terminal Inactivity Connection
            TimeRemaining Destination Color Rect Cell KeyKind InputSource Key
            InputEvent NotificationKind Notification TelnetStatus
        """.split())
        self.assertCountEqual(opendoors.__all__, expected)
        for name in expected:
            self.assertIsNotNone(getattr(opendoors, name))

    def test_operation_help(self):
        missing = [name for name in dir(opendoors.Door) if not name.startswith("_")
                   and not getattr(opendoors.Door, name).__doc__]
        self.assertEqual(missing, [])
