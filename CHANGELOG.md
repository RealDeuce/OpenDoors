# Changelog

## 6.6.0 (Unreleased)

This is the open development release. Add further compatible features and
fixes here until 6.6.0 ships. Compare changes with the last release, 6.5.0.

### Build requirements

- Lower the minimum Rust version from 1.100 to 1.88 for both Rust crates
  and for building the Python extension from source.

### Operator display

- Build the optional operator window directly with Rust, Go and Python
  without first installing an OpenDoors SDK.
- Keep the graphical window's text grid intact when `od_set_cursor()` or
  `od_try_set_cursor()` runs from a terminal with different dimensions.
  This fixes misplaced rows and incorrect cursor bounds.

## 6.5.0

Rebuild the native library and the C++, Go, Python and Rust bindings
from the same release. See the
[API table and examples](docs/guides/common-tasks.md) for each language.

### Upgrading an existing door

- Review [save keys](docs/guides/common-tasks.md#choose-a-caller-and-save-key).
  The original account text is available separately from the legacy user
  number. Large decimal accounts now consistently project to their low
  16 bits, which can change keys that depended on integer overflow.
- Full Wildcat DOOR.SYS layouts use validated SYSINFO.DAT or USERINFO.DAT
  companions during direct and inspected startup. Companions can change the
  active caller name, alias and graphics. Disable [companion discovery](docs/guides/launcher-options.md#wildcat-companion-files)
  if the door relies on primary-only values.
- Explicit paths recognize DOORDROP.INI and BBSDEV.DRP by filename.
  For a differently named record, specify the format when reading it or
  use the corresponding launcher environment variable.
- With automatic carrier detection, keep polling until shutdown to receive
  queued input after a socket half-close. Check the [writeback result](docs/reference/api/od_get_writeback_info.md)
  independently of the shutdown reason.

### Caller and session handling

- Inspect records before startup, search in format order and launch from
  a saved record. Discovery reports ambiguous and inaccessible preferred
  files. Long paths are supported without changing the control record.
- [Launch overrides](docs/guides/launcher-options.md) cover caller fields,
  connection, graphics, encoding, dimensions and time. Explicit application
  settings take precedence over portable flags. Local sessions default to
  node zero. Remote connections resolve node zero to node one.
- Preserve original fields, extensions and sub-minute time on legacy
  returns. Reject stale host files. Callers can disable writeback.
- Query the sampled time budget, set a door allowance or absolute session
  deadline, and customize warnings without charging withheld minutes.
- Inspect the launch and exit snapshots, control local display suppression
  at runtime and choose how Unix streams handle EOF. Unix prompts reach
  pipes before blocking for input. The FOSSIL switch applies only to DOS.

### Interaction and multinode support

- Configure input editing, echo, deadlines, menu defaults, bounded integers,
  pagination and on-demand selections. Batch literal colored text and fit
  display names to terminal cells.
- Poll timestamped input while escape sequences are incomplete. Use
  [standalone terminals and retained screens](docs/guides/terminal-services.md)
  for local editors, Unicode and indexed-color rendering. Query display
  capabilities and physical dimensions independently of paging length.
- Acquire independent shared or exclusive locks before, during or after a
  session. Choose portable or native locking to match other writers.
- Exercise executables in any language with the [scripted caller harness](docs/reference/python/testing.md),
  including paced input, synchronized nodes, disconnects and returned files.
