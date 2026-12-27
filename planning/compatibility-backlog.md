# Breaking changes under consideration

OpenDoors ships the C library and the C++, Go, Python and Rust bindings
under one version. A change to any component requires a coordinated release
of all five. Apply the [versioning rules](../docs/guides/versioning.md) for the
most disruptive change in that release. Record which consumers must edit
source, which must rebuild, and how to migrate before scheduling a change.

## C ABI

### Replace direct access to the global control record

The [V7 design](v7-api-design.md) proposes accessors for session state.
Programs and bindings currently depend on the size, offsets and packing
of `tODControl`. Removing that interface requires source changes and a
rebuild. Inventory the fields used by each binding and provide equivalent
operations before retiring direct access.

## Go source compatibility

### Consolidate the launcher settings in Config

Existing applications can construct `Config` by supplying all fields in
order. Adding a field breaks those literals at compile time. The C ABI is
unaffected. For the 6.x line, [ConfigEx](../docs/reference/go/index.md#configex)
embeds the existing type and adds the launcher settings.

At the next source-breaking release, consider moving those settings into
one `Config` with a useful zero value. Include an unexported zero-size
field at the start so external packages must name fields in nonempty
literals. Keep new options optional and give omitted fields their previous
behavior. Preserve comparability if applications can use the type as a map key.

Applications can migrate positional literals to `opendoors.Config{Local: true}`
or assignments on a zero value today. When consolidating the types, move
the fields from the embedded `Config` into the outer literal. Test both old
and migrated application source. Go's [compatibility guidance](https://go.dev/doc/go1compat)
recommends keyed literals for types defined in other packages.
