# Releasing OpenDoors for Go

Start with the [repository release checklist](../RELEASING.md). Run the
commands from the repository root in a POSIX shell.
Build the Go package and native library from the same candidate commit.
Local preparation and version checks work offline. Review CI separately.

Import `github.com/RealDeuce/OpenDoors/v6/go/opendoors` from the module
declared in [go.mod](../go.mod). The root module includes the canonical C sources.
[Go's major version rules](https://go.dev/ref/mod#major-version-suffixes)
require the `/v6` path suffix. Keep `go.mod` at the repository root.
The `go` directive sets the minimum toolchain version. The native release
tag supplies the module version.

## Prepare a candidate

- [ ] Check the ABI expected by the Go bridge against the candidate headers,
  layout and transport symbols. Rebuild dependent binaries and keep the
  SDK headers, import library and runtime together.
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

Put the Go toolchain on `PATH`. The standard verifier uses Git, Python 3,
CMake, Ninja, pkg-config, a C compiler and Go with cgo. The full run below
also uses Rust with cached dependencies and the i686 and x86_64 MinGW
toolchains including windres and objdump.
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
The vendored consumer also builds with `-tags opendoors_local_display`.
Use a C17 compiler and X11 headers on Linux or FreeBSD. After changing
`tools/local-display/bundled`, regenerate the cgo wrappers with
`python3 go/tools/display.py` and check them with `--check`.
For shared builds check the actual loader selection with `ldd`, `otool -L`
or MinGW `objdump -p`. Expect `libODoors.so.6.6` on FreeBSD and Linux,
`libODoors.6.6.dylib` on macOS and `ODoors66.dll` on Windows.
A 6.5 runtime cannot substitute for 6.6. After changing external SDKs use
a fresh cache or rebuild the consumer with `go build -a -tags opendoors_system .`.

## Check version selection and CI

Run `python3 go/tools/test_versions.py -v` to repeat just the offline
routing and resolution tests. The Git fixture uses file-only transport.
The second check uses a local file proxy and an empty module cache.

Check that the Git and proxy fixtures resolve the candidate and final
tags on the `/v6` module path and reject pre-module tags there. Confirm
that the unsuffixed import path rejects tags with a `/v6` module declaration.

Request the exact candidate tag when testing a prerelease. A lookup for
`@latest` can select an earlier stable release.

The [native workflow](../.github/workflows/release.yml) handles the shared
`v6.*` tags and branch rehearsals.
The [Go workflow](../.github/workflows/go.yml) has read-only permissions
and runs checks only. Revisit the filters before changing major versions.

Review the **Go bindings** run for the recorded SHA. Run missing jobs on
the candidate branch before tagging. Check Linux with the race detector,
macOS and Windows x64. For Windows x86 and the full FreeBSD run, select
the matching dispatch inputs on trusted builders. Record actual runtime
results separately from cross-link checks. Keep the platform results
with the candidate artifacts.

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
