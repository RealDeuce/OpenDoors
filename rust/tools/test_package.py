"""Check both crate payloads before an offline package build."""
from pathlib import Path
import re
import subprocess
import unittest

RUST = Path(__file__).resolve().parents[1]


class Contents(unittest.TestCase):
    def test_crates(self):
        for name in ("opendoors", "opendoors-sys"):
            with self.subTest(name=name):
                files = subprocess.check_output(
                    ["cargo", "package", "--allow-dirty", "--offline", "--locked",
                     "--list", "-p", name], cwd=RUST, text=True, timeout=60).splitlines()
                payload = {file.replace("\\", "/") for file in files}
                required = {"Cargo.toml", "src/lib.rs", "README.md", "LICENSE"}
                if name == "opendoors":
                    required.update(f"examples/{ex}.rs" for ex in ("hello", "vote", "ski", "binary", "terminal", "bitmap", "operator"))
                else:
                    required.update(("build.rs", "src/unix.rs", "src/windows.rs",
                                     "src/windows_console.rs"))
                self.assertFalse(required - payload, sorted(required - payload))
                self.assertEqual((RUST / name / "LICENSE").read_bytes(),
                                 (RUST.parent / "LICENSE").read_bytes())
                for file in payload:
                    self.assertFalse(file.endswith((".so", ".a", ".dll", ".exe", ".log", ".syn")))

    def test_verifier_checks_both_distributions(self):
        from types import SimpleNamespace
        from unittest.mock import patch
        import verify

        options = SimpleNamespace(generator=None, architecture=None, local_display=False,
                                  bindings=None, extended=True)
        work = RUST / "target"
        with (patch.object(verify.sys, "platform", "darwin"),
              patch.object(verify.subprocess, "run") as run,
              patch.object(Path, "read_bytes", return_value=b"fixture"),
              patch.object(Path, "is_file", return_value=True)):
            verify.verify(work, options)
        commands = [tuple(map(str, call.args[0])) for call in run.call_args_list]
        build = next(cmd for cmd in commands if cmd[:2] == ("cmake", "--build"))
        self.assertEqual(build[build.index("--parallel") + 1], "1",
                         "macOS example targets copy the same files after linking")
        for script in ("tools/test_stage.py", "tools/test_bundled.py", "tools/test_consumer.py"):
            self.assertTrue(any(script in command for command in commands), script)
        self.assertFalse(any(cmd[:2] == ("cargo", "package") for cmd in commands))
        self.assertEqual(sum("tools/check_abi.py" in cmd for cmd in commands), 3)
        self.assertEqual(commands[-1][1:3], ("tools/manual.py", "--check-rustdoc"))
        self.assertEqual(Path(commands[-1][-1]).parts[-2:], ("doc", "opendoors"))
        self.assertEqual(sum("tools/test_examples.py" in cmd for cmd in commands), 3)

    def test_safe_consumers(self):
        crate = RUST / "opendoors"
        for path in [*crate.glob("examples/**/*.rs"), crate / "tests/portable.rs"]:
            self.assertNotRegex(path.read_text(encoding="utf-8"),
                                re.compile(r"\b(unsafe|opendoors_sys)\b"), path)

    def test_offline_display_configuration(self):
        from types import SimpleNamespace
        from unittest.mock import patch
        import verify

        options = SimpleNamespace(generator=None, architecture=None, local_display=True)
        def stop_at_configuration(args, **kwargs):
            if args[:2] == ("cmake", "-S"):
                raise SystemExit

        with patch.object(verify.subprocess, "run", side_effect=stop_at_configuration) as run:
            with self.assertRaises(SystemExit):
                verify.verify(RUST / "target", options)
        flags = run.call_args.args[0]
        self.assertIn("-DOPENDOORS_BUILD_LOCAL_DISPLAY=ON", flags)
        self.assertIn("-DSYNCTERM_DEPENDENCY_DOWNLOADS=OFF", flags)

    def test_c_examples(self):
        examples = RUST.parent / "examples"
        build = (examples / "CMakeLists.txt").read_text()
        for name in ("chat", "diag", "hello", "music", "ski", "vote"):
            self.assertIn(f"opendoors_add_example(ex_{name} ex_{name}.c", build)
            self.assertTrue((examples / f"ex_{name}.c").is_file())
        for file in ("data/door.cfg", "data/DORINFO1.DEF", "ex_votio.h", "ex_votio.c"):
            self.assertTrue((examples / file).is_file())


if __name__ == "__main__":
    unittest.main()
