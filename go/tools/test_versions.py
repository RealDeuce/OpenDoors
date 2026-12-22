"""Rehearse discovery against disposable local Git history and a file proxy."""

import fnmatch
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile
import unittest

from test_build import MODULE, ROOT

LEGACY = ("v6.3.0-rc1", "v6.3.0")
GO = "v0.1.0"
NATIVE = "v6.4.0"


class Versions(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.work = Path(temp.name).resolve()
        self.repo = self.work / "history"
        self.repo.mkdir()
        # Only Git file transport is permitted, even for an unexpected URL.
        self.env = dict(os.environ, GOENV="off", GOWORK="off", GOTOOLCHAIN="local",
                        GOPROXY="direct", GOMODCACHE=str(self.work / "modules"),
                        GOPRIVATE="", GONOPROXY="none", GOSUMDB="off", GOAUTH="off",
                        GOVCS="*:git", GIT_CONFIG_NOSYSTEM="1", GIT_ALLOW_PROTOCOL="file",
                        GIT_TERMINAL_PROMPT="0", GIT_CONFIG_GLOBAL=os.devnull,
                        GIT_CONFIG_COUNT="1", GIT_CONFIG_KEY_0=f"url.{self.repo.as_uri()}.insteadOf",
                        GIT_CONFIG_VALUE_0="https://" + MODULE)
        self.refs = []

    def git(self, *args):
        return subprocess.check_output(
            ["git", "-c", "user.name=Fixture", "-c", "user.email=offline@example.invalid",
             "-c", "commit.gpgsign=false", *args], env=self.env, cwd=self.repo,
            timeout=30, text=True).strip()

    def revision(self, version):
        (self.repo / "fixture").write_text(version)
        self.git("add", ".")
        self.git("commit", "-qm", "placeholder")
        self.refs.append(f"{self.git('rev-parse', 'HEAD')} refs/tags/{version}\n")
        # Synthetic advertisement in the fixture only. Never operate on the
        # checkout's Git database or use a release command.
        # Git treats a CR before the LF as part of the advertised tag name.
        (self.repo / ".git/packed-refs").write_bytes("".join(self.refs).encode("ascii"))

    def resolve(self, query, expected):
        result = subprocess.run(["go", "list", "-m", "-f", "{{.Version}}", MODULE + "@" + query],
                                cwd=self.work, env=self.env, capture_output=True,
                                text=True, timeout=60)
        if expected is None:
            self.assertNotEqual(result.returncode, 0, query)
            self.assertRegex(result.stderr, "go.mod|major version|no such file|cannot find")
        else:
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(result.stdout.strip(), expected, query)

    def test_selection(self):
        self.git("init", "-q", "-b", "main")
        for tag in LEGACY:
            self.revision(tag)
        self.resolve("latest", LEGACY[-1] + "+incompatible")
        (self.repo / "go.mod").write_bytes((ROOT / "go.mod").read_bytes())
        self.revision(GO)
        self.revision(NATIVE)
        self.env["GOMODCACHE"] = str(self.work / "direct")
        self.resolve("latest", GO)
        self.resolve(GO, GO)
        for tag in LEGACY:
            self.resolve(tag, tag + "+incompatible")
        self.resolve(NATIVE, None)

        proxy = self.work / "proxy"
        index = proxy / re.sub("[A-Z]", lambda m: "!" + m[0].lower(), MODULE) / "@v"
        index.mkdir(parents=True)
        # Proxies list only valid canonical module versions. A native tag
        # containing a go.mod with the wrong major cannot enter this list.
        versions = [t + "+incompatible" for t in LEGACY] + [GO]
        (index / "list").write_text("\n".join(versions) + "\n")
        for v in versions:
            (index / (v + ".info")).write_text(json.dumps(
                {"Version": v, "Time": "2026-01-01T00:00:00Z"}))
            mod = (ROOT / "go.mod").read_text() if v == GO else "module " + MODULE + "\n"
            (index / (v + ".mod")).write_text(mod)
        self.env.update(GOPROXY=proxy.as_uri(), GOMODCACHE=str(self.work / "proxycache"))
        self.resolve("latest", GO)
        for v in versions:
            self.resolve(v, v)
        self.resolve(NATIVE, None)

    def test_release_routing(self):
        workflow = (ROOT / ".github/workflows/release.yml").read_text()
        native_tags = re.findall(r"^      - '([^']+)'$", workflow.split("permissions:")[0], re.M)
        self.assertEqual(native_tags, ["v6.*"])
        self.assertIn("github.ref_type == 'branch' || startsWith(github.ref, 'refs/tags/v6.')", workflow)
        self.assertIn('python3 tools/check_version.py --tag "$GITHUB_REF_NAME"', workflow)
        self.assertIn("python3 unit/tools/check.py", workflow)
        self.assertIn("full: true", workflow)
        for tag in (*LEGACY, NATIVE, NATIVE + "-rc1", GO, "v0.2.0-rc1", "v1.0.0"):
            native = any(fnmatch.fnmatchcase(tag, pattern) for pattern in native_tags)
            self.assertEqual(native, tag.startswith("v6."))


if __name__ == "__main__":
    unittest.main()
