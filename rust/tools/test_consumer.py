"""Build ordinary applications from the packaged crates and a local Git remote."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

from stage import RUST, stage
from test_bundled import clean_env

HELLO = """use opendoors::{Door, Result};

fn main() -> Result<()> {
    Door::builder().program("Hello", "1").parse_args()?.run(|door| {
        let name = door.user()?.name;
        door.println(format_args!("Hello, {name}!"))?;
        Ok(())
    })?;
    println!("Session complete");
    Ok(())
}
"""


def run(cwd, env, *args, **kwargs):
    print("+", cwd.name, *args, flush=True)
    return subprocess.run(args, cwd=cwd, env=env, check=True, timeout=300, **kwargs)


def consumer(work, env, source):
    app = work / "consumer"
    run(work, env, "cargo", "new", "--bin", "--vcs", "none", app)
    (app / "src/main.rs").write_text(HELLO)
    if source:
        # Cargo considers even local file:// clone operations online. Only the
        # local Git fixture and a directory replacement for crates.io are used.
        local = dict(env, CARGO_NET_OFFLINE="false", GIT_ALLOW_PROTOCOL="file")
        run(app, local, "cargo", "add", "opendoors", "--git", source.as_uri())
    else:
        run(app, env, "cargo", "add", "opendoors")
    run(app, env, "cargo", "build", "--locked")
    target = Path(env["CARGO_TARGET_DIR"]) / env.get("CARGO_BUILD_TARGET", "") / "debug"
    dest = work / "moved"
    dest.mkdir()
    binary = target / ("consumer.exe" if os.name == "nt" else "consumer")
    moved = dest / binary.name
    shutil.move(binary, moved)
    result = run(dest, env, moved, "--local", "--silent", capture_output=True)
    if b"Session complete" not in result.stdout:
        raise AssertionError((result.stdout, result.stderr))
    if os.name != "nt" and b"Hello," not in result.stdout:
        raise AssertionError(result.stdout)
    if not source:
        run(app, env, "cargo", "build", "--locked", "--features", "opendoors/local-display")
        # A second dependency can disable its own defaults without overriding
        # the safe crate's request for the same bundled native library.
        run(app, env, "cargo", "add", "opendoors-sys", "--no-default-features")
        tests = app / "tests"
        tests.mkdir()
        shutil.copyfile(RUST / "opendoors-sys/tests/local.rs", tests / "local.rs")
        run(app, env, "cargo", "test", "--locked", "--test", "local")


class Consumer(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.work = Path(tmp.name).resolve()
        self.env = clean_env(self.work)
        self.vendor = self.work / "vendor"
        run(RUST, self.env, "cargo", "vendor", "--locked", "--offline", self.vendor,
            stdout=subprocess.DEVNULL)
        home = self.work / "cargo-home"
        home.mkdir()
        (home / "config.toml").write_text(
            '[source.crates-io]\nreplace-with = "local"\n[source.local]\n'
            f'directory = {json.dumps(str(self.vendor))}\n')
        self.home = home

    def test_archives(self):
        project = self.work / "release"
        stage(project)
        run(project, self.env, "cargo", "package", "--workspace", "--locked", "--offline")
        packages = self.work / "target/package"
        archives = sorted(packages.glob("*.crate"))
        self.assertEqual(len(archives), 2)
        for archive in archives:
            # Cargo already extracted and verified this exact archive.
            dest = self.vendor / archive.stem
            shutil.copytree(packages / archive.stem, dest)
            files = {p.relative_to(dest).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest()
                     for p in dest.rglob("*") if p.is_file()}
            if archive.name.startswith("opendoors-sys-"):
                self.assertIn("native/src/ODLog.c", files)
                self.assertIn("native/third_party/trio/README", files)
            else:
                self.assertIn("examples/hello.rs", files)
                self.assertIn("examples/binary.rs", files)
                self.assertIn("src/transport.rs", files)
            self.assertFalse(any(path.endswith((".dll", ".exe", ".a", ".so")) for path in files))
            checksum = hashlib.sha256(archive.read_bytes()).hexdigest()
            (dest / ".cargo-checksum.json").write_text(json.dumps({"files": files, "package": checksum}))
        env = dict(self.env, CARGO_HOME=str(self.home), CARGO_TARGET_DIR=str(self.work / "fresh"))
        consumer(self.work, env, None)

    def test_git(self):
        repo = self.work / "remote"
        stage(repo / "rust")
        for path in (repo / "rust/opendoors-sys/native").iterdir():
            path.rename(repo / path.name)
        (repo / "rust/opendoors-sys/native").rmdir()
        env = dict(self.env, CARGO_HOME=str(self.home), GIT_CONFIG_GLOBAL=os.devnull,
                   GIT_CONFIG_NOSYSTEM="1", GIT_TERMINAL_PROMPT="0")
        run(repo, env, "git", "init", "-q")
        run(repo, env, "git", "add", ".")
        run(repo, env, "git", "-c", "user.name=Fixture", "-c", "user.email=fixture@example.invalid",
            "commit", "-qm", "Local consumer fixture")
        consumer(self.work, env, repo)


if __name__ == "__main__":
    unittest.main()
