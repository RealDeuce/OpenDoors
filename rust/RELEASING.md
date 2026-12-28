# Releasing OpenDoors for Cargo

Start with the [repository release checklist](../RELEASING.md).
Build `opendoors` and `opendoors-sys` from the same commit and match both
versions to [VERSION](../VERSION).
Publication is manual. The CI workflow has read-only repository access
and contains no publishing step. No registry credentials are needed to
prepare and test the packages.

## Prepare a candidate

Use a clean, reviewed checkout. Confirm that the tests pass
on the intended targets. Review the [platform table](README.md#target-and-runtime-coverage)
and describe any unverified targets explicitly.

Use the same revision for the staged archives, installed SDK tests and
bundled sources. Check both Telnet BINARY accessors in the SDK headers
and exports. Verify that installed mode rejects 6.4 headers.

1. Keep both crate versions synchronized with `VERSION`. Regenerate
   bindings after header changes and review the ABI and declaration table.
   Set the safe crate's dependency floor to the first raw crate providing
   every API it uses (for example, `~6.6.0` for a 6.6.0 minimum).
   Refresh the Rust and Python lockfiles.
2. Run [Rust MSRV](../.github/workflows/rust-msrv.yml) manually on the
   candidate branch and confirm the run's commit SHA. Record the run URL
   and the minimum versions found for the Rust workspace and Python
   extension. The Linux search checks all features and targets, including
   examples, with each project's locked dependencies.

   Review any difference from the declared minimum. Discovery ignores
   `rust-version` constraints, including those of dependencies. Confirm
   both **Check declared minimum** jobs pass with those constraints enforced.
   If the policy changes, update `rust/Cargo.toml`, `python/Cargo.toml`,
   the binding READMEs, Rust guide and Python release prerequisites as
   applicable. Rerun the workflow on the revised candidate.
3. Verify both names on crates.io, including any underscore variants.
   A missing index entry reserves nothing. For subsequent releases check
   the owner list for each crate and confirm the release account can publish.
   Review the repository URL, license texts, project notices and changes
   since the previous release.
4. From the repository root run the following with all locked dependencies
   cached. Pick a new staging directory for each candidate.

```sh
python3 rust/tools/verify.py --bindings all --extended
python3 rust/tools/stage.py build/rust-release
cd build/rust-release
cargo package --workspace --locked --offline
cargo package -p opendoors-sys --list --locked --offline
cargo package -p opendoors --list --locked --offline
cargo doc --workspace --features opendoors/async --no-deps --locked --offline
```

Unset `OPENDOORS_PREFIX` and `OPENDOORS_LINK` before packaging or
publishing. The stage contains both crates in a workspace, including
`opendoors-sys/native`. Only publish from that staged workspace.
The original checkout keeps the native sources outside the crate, where
Cargo would omit them from a direct package. Inspect the two archives
under `target/package` (or `CARGO_TARGET_DIR/package`). Confirm the raw
archive contains the source, private and public headers, icons, bitmap,
resource script, Trio files, the bundled display profile, SyncTERM sources
and both SyncTERM and Unicode licenses. Build a packaged consumer with
`--features opendoors/local-display` using C17 and X11 headers on Unix
except macOS. Check for unexpected or local files.

The consumer checks use Cargo's unpacked archives as a directory source
alongside the three cached build dependencies. Cargo resolves the public
version dependency in a fresh project with a separate Cargo home. A second
project tests a disposable local Git repository. Both applications must
run from a new directory without the OpenDoors SDK. The published packages
target x86-64 Linux for docs.rs. Its sandbox requires the build script to
work with read-only sources, a writable output directory and no network.

## Publish when authorized

The release owner signs into crates.io via GitHub and verifies the account
email. For a manual release use a scoped crates.io token with the required
new-crate or update permission through Cargo's credential provider.
Keep secrets out of the checkout, logs, command arguments and chat.
See [Cargo's publishing guide](https://doc.rust-lang.org/cargo/reference/publishing.html).
Versions are immutable. Review the staged commit and dry run before each
upload. These steps require access to the live registry.

1. In the staged workspace run `cargo publish --dry-run --locked -p opendoors-sys`.
   With explicit release authorization, run `cargo publish --locked -p opendoors-sys`.
2. Wait for the exact version to resolve from crates.io. Check its owner,
   archive and docs.rs build. If Cargo timed out, inspect the registry
   before retrying.
3. Run `cargo publish --dry-run --locked -p opendoors`. Check resolution of
   the registry copy of `opendoors-sys`. Publish the safe crate with
   `cargo publish --locked -p opendoors` only after the raw crate is available.
4. Check both owner lists and docs.rs pages. In a fresh directory outside
   the repository with no Cargo source replacements and no SDK overrides,
   run `cargo new --bin door-smoke`, enter it, then run `cargo add opendoors`.
   Copy the [Hello example](opendoors/README.md) into `src/main.rs`.
   Run `cargo build --locked`, inspect `cargo tree` for the intended
   registry versions and run `cargo run --locked -- --local --silent`.
   Press a key to exit. Repeat with the executable alone in a fresh
   directory. Record target, versions, release commit and results.

## Redistribution

Review the [license](../LICENSE), especially section 6 on distributing
linked executables. The manifests use LGPL-2.0-or-later as indicated by
the OpenDoors source notices. Both packages include the repository's
LGPL 2.1 text. Preserve the native copyright notices and the separate
[Trio permission notice](../third_party/trio/README).

The default build statically links native OpenDoors code into a Rust
application. Plan for recipients to be able to modify the library and
relink the application. One approach includes the corresponding library
sources and changes, the application source or suitable relinkable objects,
and sufficient build instructions and tools. Check the actual distributed
artifact, including Rust library code, before choosing a distribution
method. Using an installed shared C library changes the native linkage
but does not resolve every licensing question for the Rust components.
