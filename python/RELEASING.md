# Releasing OpenDoors for Python

Start with the [repository release checklist](../RELEASING.md). Run these
commands from the repository root in a clean checkout of the reviewed
commit. Stop on any failure. The [Python workflow](../.github/workflows/python.yml) builds
and tests candidates with read-only repository permissions. Neither it
nor the native Release workflow publishes to PyPI. Local rehearsal needs
no registry credentials.

## Prepare a candidate

- [ ] Match the Python distribution version in [Cargo.toml](Cargo.toml)
  to [VERSION](../VERSION). [pyproject.toml](pyproject.toml) takes
  the version from that manifest. The private extension crate stays
  `publish = false`. Check the distribution name `opendoors`, the
  `opendoors._native` module, Python minimum, PyO3 features and metadata.
- [ ] Use the C sources, both Rust crates and Python extension from the
  same commit. Match the raw crate to [VERSION](../VERSION) and check the safe
  crate's dependency floor per the [Cargo checklist](../rust/RELEASING.md).
  Refresh and review both [Python](Cargo.lock) and [Rust](../rust/Cargo.lock)
  lockfiles after version changes. The staged source distribution includes
  both crates, so Python packaging can run before crates.io publication.
- [ ] Review the [README](README.md), [door guide](../docs/guides/python.md),
  examples and release notes.
  Record the commit, versions and intended platforms. Use a fresh output
  directory so files from earlier runs cannot enter this candidate.

Prepare GIL-enabled CPython 3.11 or later, pip with `--python` support,
maturin 1.14 or later in the 1.x series, mypy, Rust 1.100 or later with
rustfmt and Clippy, a C toolchain, CMake, platform SDK tools and the
[documentation prerequisites](../docs/requirements.txt). Both Cargo
lockfiles must resolve offline. A populated Cargo directory source works.

```sh
unset OPENDOORS_PREFIX OPENDOORS_LINK
export PYTHONDONTWRITEBYTECODE=1
sha=$(git rev-parse HEAD)
py_version=$(python3 -c 'import tomllib; print(tomllib.load(open("python/Cargo.toml", "rb"))["package"]["version"])')
python3 python/tools/verify.py --offline --dist build/python-dist
```

Use only the verifier's staged distributions. [Python staging](tools/stage.py)
uses [Rust staging](../rust/tools/stage.py) to bring the native sources and
Rust crates inside the archive and adds license files for the wheel.
A direct checkout build uses sibling paths and lacks the staged notices.
The verifier enables `local-display` for both wheel builds. Use a C17
toolchain with atomics and X11 headers on Linux or FreeBSD. Confirm the
SyncTERM and Unicode licenses are in the wheel. On macOS, distribute the
Quartz text helper separately.

Check that the verifier rebuilt a wheel from the unpacked source, installed
both wheels separately and passed the external consumer and example tests.
Inspect the loader report for missing libraries or an external OpenDoors
dependency. Save the printed SHA-256 hashes. Check the exact name, version
and `Requires-Python` in the wheel's `METADATA` and the archive's `PKG-INFO`.
For a local install check on a matching host use a fresh environment.

```sh
python3 -m venv --without-pip build/python-smoke
python3 -m pip --python build/python-smoke install --no-index --no-deps \
  --only-binary=:all: --find-links build/python-dist "opendoors==$py_version"
build/python-smoke/bin/python -I python/examples/hello.py --local --silent
```

Press a key to return. On Windows use `Scripts/python.exe` in the
environment. Keep this local wheel separate from the eventual upload set.

## Collect the reviewed files

Select one `opendoors-<version>.tar.gz` source distribution and four
`opendoors-<version>-cp311-abi3-<platform>.whl` files. Use the Linux
source archive if its payload matches the reviewed staged files and the
other platforms' source archives. Compare extracted contents when hashes
differ. Check Windows line endings as part of that comparison.

| Target | Required platform tag | Check on each candidate |
| --- | --- | --- |
| Linux x86-64, glibc 2.34 or newer | `manylinux_2_34_x86_64` | Review the manylinux audit, imported libraries and required symbol versions. |
| Windows x64 | `win_amd64` | Verify the x64 console build, `python3.dll` and runtime imports. |
| macOS Intel | `macosx_10_12_x86_64` | Check the Mach-O minimum OS and x86-64 slice. |
| macOS Apple Silicon | `macosx_11_0_arm64` | Check the Mach-O minimum OS and arm64 slice. |

These tags describe the Python extensions. The separate Intel C SDK
targets 10.13. A wheel's minimum OS tag does not establish that every
supported CPython runs on that OS. Use GIL-enabled CPython. Review a
changed tag or ABI before accepting a replacement wheel. For Linux,
keep the audit report with the candidate evidence and exclude unverified
builds. FreeBSD remains a local build. There is no musllinux, Linux
arm64 or 32-bit Windows wheel in this release plan.

Find the **Python bindings** run for the reviewed commit. A native Release
run has different artifacts. If path filters omitted Python, run the
Python workflow on the candidate branch and check its SHA again.

```sh
gh run list --workflow python.yml --commit "$sha"
```

Set `py_run` to the selected Python run ID. Confirm the repository, ref
and `headSha`, then wait for all wheel and ABI3 jobs to succeed.

```sh
gh run view "$py_run" --json headBranch,headSha,event,url
gh run watch "$py_run" --exit-status
gh run download "$py_run" --pattern 'python-*' --dir "build/python-$py_run"
upload="build/pypi-$py_version-$sha"
mkdir "$upload"
```

- [ ] Keep the per-runner directories separate. Compare each file with
  the digest printed by its build job. Each runner produces a source
  archive with the same filename. Inspect their contents and select
  **one verified source archive**. Investigate unexpected differences.
- [ ] Check `cp311-abi3` and the actual OS and architecture for each wheel.
  The workflow builds with 3.12 and reuses the wheel on 3.11 and 3.13–3.15.
  Review the Linux runtime baseline, macOS deployment targets and Windows
  x64 console imports. Record gaps and run live BBS smoke tests with
  disposable caller data on release targets.
- [ ] Check [PyPI's accepted platform tags](https://github.com/pypi/warehouse/blob/main/warehouse/utils/wheel.py).
  Keep FreeBSD wheels for local distribution. Exclude plain `linux_x86_64`
  wheels from PyPI too. For Linux use an audited compatible manylinux
  build. Never rename a wheel to claim a different platform.
- [ ] Complete the [redistribution review](#redistribution). Copy only the
  selected source archive and one verified wheel per approved target to
  the empty `$upload` directory. Keep job URLs and approval records outside
  it. Use [Twine](https://twine.readthedocs.io/en/stable/) to check the exact
  set on the release host. Review the manifest below against the job logs.

```sh
python3 -m twine check --strict "$upload"/*
python3 - "$upload" > "$upload.sha256" <<'PY'
import hashlib, pathlib, sys
for path in sorted(pathlib.Path(sys.argv[1]).iterdir()):
    with path.open("rb") as stream:
        print(hashlib.file_digest(stream, "sha256").hexdigest(), path.name)
PY
```

**Stop here for review.** Keep the selected files unchanged. A successful
metadata check alone cannot establish platform compatibility.

## Publish when authorized

Use the verified final native tag and confirm its commit equals the
reviewed SHA. If it changed, repeat preparation and review. Confirm the
normalized PyPI name, owner list, release permissions and unused Python
version. A missing index entry reserves nothing. The owner needs a verified
email and [two-factor authentication](https://docs.pypi.org/your-account/two-factor-authentication/).
TestPyPI has separate accounts, credentials and uploads.

The current release path is manual. For a new project the first
[manual upload](https://packaging.python.org/en/latest/tutorials/packaging-projects/)
uses an account-wide PyPI API token. Revoke it after creating the project
and scope subsequent tokens to that project. Supply the token at Twine's
hidden prompt. Keep it outside Git, arguments, logs and chat.

**The following command publishes to production.** After explicit approval,
recheck the exact filenames and hashes, then upload the reviewed files once.

```sh
python3 -m twine upload --repository-url https://upload.pypi.org/legacy/ "$upload"/*
```

If automating later, use a separately reviewed
[Trusted Publisher](https://docs.pypi.org/trusted-publishers/creating-a-project-through-oidc/)
bound to the repository, release workflow and protected environment.
A pending publisher can create the first release. Give only the publishing
job [OIDC permission](https://docs.pypi.org/trusted-publishers/using-a-publisher/).
It should consume the approved files directly and leave the build and test
jobs read-only.

## Verify the published release

Compare the full set of filenames and SHA-256 digests with the saved
manifest using the [PyPI release JSON](https://docs.pypi.org/api/json/#get-a-release).
Check the project page, README rendering, links and owners.

```sh
python3 - "$py_version" > "$upload.pypi.sha256" <<'PY'
import json, sys, urllib.request
url = f"https://pypi.org/pypi/opendoors/{sys.argv[1]}/json"
with urllib.request.urlopen(url, timeout=30) as response:
    for file in sorted(json.load(response)["urls"], key=lambda f: f["filename"]):
        print(file["digests"]["sha256"], file["filename"])
PY
diff -u "$upload.sha256" "$upload.pypi.sha256"
```

On each wheel platform set `smoke` to a new directory outside the checkout.
Use a clean interpreter with no extra indexes, local package sources or SDK
overrides. Force the exact wheel from PyPI so a source build cannot hide a
missing wheel.

```sh
python3 -m venv --without-pip "$smoke"
cp python/examples/hello.py "$smoke/"
python3 -m pip --isolated --python "$smoke" install --no-cache-dir \
  --index-url https://pypi.org/simple --only-binary=:all: "opendoors==$py_version"
(cd "$smoke" && bin/python -I hello.py --local --silent)
```

Press a key. Record the version, selected filename, Python version,
platform and result. Update the availability statements after verification.

## Recover from failures

After a timeout or partial upload, compare PyPI with the saved manifest
before retrying. Submit only missing files whose hashes match the approved
copies. Stop on a digest mismatch. Do not rebuild or overwrite an existing
filename. For a defective release, review [yanking](https://docs.pypi.org/project-management/yanking/)
with the owner. It affects the whole release. Document the issue and
prepare a corrected Python version.

## Redistribution

Review the [license](../LICENSE), [Rust redistribution notes](../rust/RELEASING.md#redistribution)
and transitive dependencies for the actual artifacts. Inspect the wheel's
license directory for `LICENSE`, `TRIO-NOTICE` and `RUST-NOTICES`.
Compare [Rust notices](RUST-NOTICES) with the locked dependencies and the
standard library used for each wheel. Run `cargo tree --locked --offline
--edges normal,no-proc-macro` in `python/` to identify runtime dependencies
on the build host. Review changes before updating the notices. Keep the matching
source archive, including the Python sources and typing files, Rust crates,
native headers and sources, Windows resources, Trio files and notices.
Follow the [rebuild instructions](README.md#building-from-the-source-distribution)
with a modified library and a fresh Cargo target directory. Confirm the
resulting wheel works in a clean environment.
