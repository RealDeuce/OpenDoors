# Releasing OpenDoors for Go

Start with the [repository release checklist](../RELEASING.md). Run the
commands from the repository root in a POSIX shell. Use the reviewed native
6.4.0 commit for the first Go release. The first module version is `v6.4.0`.
Local preparation and version checks work offline. Review CI separately.

| Item | First candidate |
| --- | --- |
| Shared native and Go tag | `v6.4.0` (first RC `v6.4.0-rc1`) |
| Native ABI | `6.4` |
| Module declared in [go.mod](../go.mod) | `github.com/RealDeuce/OpenDoors/v6` |
| Package imported by doors | `github.com/RealDeuce/OpenDoors/v6/go/opendoors` |

The root module includes the canonical C sources.
[Go's major version rules](https://go.dev/ref/mod#major-version-suffixes)
require the `/v6` path suffix. Keep `go.mod` at the repository root.
The `go` directive sets the minimum toolchain version. The native release
tag supplies the module version.

## Prepare a candidate

- [ ] Confirm the candidate includes the 6.4 ABI change. The MinGW layout
  of `tODControl` changed after 6.3.0. Rebuild dependent binaries and keep
  the SDK headers, import library and runtime together. The Go bridge
  accepts 6.4.x headers and checks layout and transport symbols.
- [ ] Review the [Go API](opendoors/), [guide](../docs/guides/go.md),
  [contract](contract.tsv), [examples](examples/) and release notes.
  The [version fixture](tools/test_versions.py) and
  [archive test](tools/test_build.py) read the root `VERSION` file.
- [ ] Check the files in the reviewed commit. Include `go.mod`, `sources.go`,
  `src/`, `include/`, the private wrappers, both Windows resource objects
  and the license. Review the full repository for files that should stay
  out of the public module. Consumers need no separate source archive.
- [ ] After resource changes regenerate with `python3 go/tools/resources.py`
  and review both objects before freezing the commit. The verifier checks
  reproducibility with both MinGW windres tools.

Use the [verification prerequisites](VERIFICATION.md#reproduce-the-checks)
including the cached Rust dependencies and both MinGW cross-compilers.
Stop on any failure. Record the full commit ID and keep it for publication.

```sh
test -z "$(git status --porcelain)"
sha=$(git rev-parse HEAD)
module=github.com/RealDeuce/OpenDoors/v6
go_tag="v$(cat VERSION)"
printf '%s %s %s\n' "$module" "$go_tag" "$sha"
git ls-tree -r --name-only "$sha"
GOWORK=off GOTOOLCHAIN=local GOPROXY=off go mod tidy -diff
python3 go/tools/verify.py --rust --cross-windows
```

The verifier builds a fresh SDK, checks the wrappers and exercises bundled
and `-tags opendoors_system` builds. Check the external consumer, archive,
vendored tree, cache invalidation, Hello, Vote, Ski and Binary results.
The bundled executable should have no external OpenDoors dependency.
For shared builds check the actual loader selection with `ldd`, `otool -L`
or MinGW `objdump -p`. Expect `libODoors.so.6.4` on FreeBSD and Linux,
`libODoors.6.4.dylib` on macOS and `ODoors64.dll` on Windows.
A 6.3 runtime cannot substitute for 6.4. After changing external SDKs use
a fresh cache or rebuild the consumer with `go build -a -tags opendoors_system .`.

## Check version selection and CI

Run `python3 go/tools/test_versions.py -v` to repeat just the offline
routing and resolution tests. The Git fixture uses file-only transport.
The second check uses a local file proxy and an empty module cache.

| Query | Expected result |
| --- | --- |
| Unsuffixed path before the module exists | Git selects `v6.3.0+incompatible` for latest. |
| Historical `v6.3.0-rc1` and `v6.3.0` | Git resolves both with `+incompatible` on the unsuffixed path and rejects both on `/v6`. |
| Exact `v6.4.0-rc1` and `v6.4.0` | Git and the local proxy resolve both on `/v6`. Git rejects both on the unsuffixed path. |
| Latest on `/v6` after the final tag | Git and the local proxy select `v6.4.0`. |

For the first candidate, request
`github.com/RealDeuce/OpenDoors/v6/go/opendoors@v6.4.0-rc1` explicitly.
Before the final tag exists, a direct Git lookup for `@latest` can select
the older stable `v6.3.0` tag, which lacks a module declaration.

The [native workflow](../.github/workflows/release.yml) handles the shared
`v6.*` tags and branch rehearsals.
The [Go workflow](../.github/workflows/go.yml) has read-only permissions
and runs checks only. Revisit the filters before changing major versions.

Review the **Go bindings** run for the recorded SHA. Run missing jobs on
the candidate branch before tagging. Check Linux with the race detector,
macOS and Windows x64. For Windows x86 and the full FreeBSD run, select
the matching dispatch inputs on trusted builders. Record actual runtime
results separately from cross-link checks. Check the [verification record](VERIFICATION.md)
for outstanding platform evidence.

## Publish when authorized

**Obtain release owner approval for Go and native distribution on the
same tag and SHA.** Follow the [native tagging steps](../RELEASING.md#4-publish-a-candidate-then-the-final-release)
once per approved RC or final release. Pushing that tag makes the module
version public immediately, even if a subsequent GitHub job fails. There
is no additional Go tag, registry login or archive upload. See
[Publishing a module](https://go.dev/doc/modules/publishing).

Confirm the peeled remote tag points to the reviewed SHA. Use the actual
shared tag in `tag` for this check.

```sh
git ls-remote --tags origin "refs/tags/$tag" "refs/tags/$tag^{}"
```

## Verify the published release

After the final tag is public, use a fresh directory **outside the checkout**
and a normal public Go environment with checksum verification enabled.
These commands can trigger public proxy discovery. Keep the saved
`module` and `go_tag` values and copy the reviewed Hello source.

```sh
root=$(pwd)
smoke=$(mktemp -d) && (
  set -e
  mkdir "$smoke/app"
  cd "$smoke/app"
  export GOWORK=off CGO_ENABLED=1 GOMODCACHE="$smoke/cache"
  go mod init example.org/door-smoke
  cp "$root/go/examples/hello/main.go" .
  go get "$module/go/opendoors@$go_tag"
  test "$(go list -m -f '{{.Version}}' "$module")" = "$go_tag"
  go mod download -json "$module@$go_tag"
  go mod verify
  go build -o hello .
  go version -m ./hello
  ./hello --local --silent
  go list -m "$module@latest"
  go mod vendor
  GOPROXY=off go build -mod=vendor -o hello-vendored .
  ./hello-vendored --local --silent
  go clean -modcache
)
```

Press a key to exit each copy of Hello. Check the exact version, module sums and
`@latest` independently. Repeat the consumer test with the matching
shared SDK and `-tags opendoors_system`. Save the results and remove
the disposable directory. If discovery is delayed, verify the public tag
and retry the lookup later. Leave published tags immutable. For a defect,
document the affected version and prepare a new shared release from a
reviewed commit.

## Redistribution

Review the [license](../LICENSE), especially section 6, and the notices
in each source file. Preserve copyright notices and applicable
[Trio terms](../third_party/trio/README). The default build includes
native library code in the executable. Prepare the corresponding library
source and modifications, application source or relinkable objects, and
instructions and tools for rebuilding with a modified library. Test those
instructions on a clean machine. For shared builds document the ABI,
library replacement procedure and loader path. Review the linked Go
components as well as the native library for the actual distribution.
