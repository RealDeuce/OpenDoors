# Raw Rust bindings

[Rust guide](../../guides/rust.md) · [Session and errors](index.md) · [Display and input](terminal.md) · [Binary I/O and services](services.md)

The `opendoors-sys` package exposes unsafe declarations under
`opendoors_sys`. Use it for direct integration with the 6.4 C ABI.
For application code with checked ownership and cleanup, see the
[safe crate](index.md).

## Finding a declaration

The crate selects the checked-in [Unix declarations](https://github.com/RealDeuce/OpenDoors/blob/master/rust/opendoors-sys/src/unix.rs)
or [Windows declarations](https://github.com/RealDeuce/OpenDoors/blob/master/rust/opendoors-sys/src/windows.rs)
for the target. Function names match the native exports. Use the
[C function index](../api/index.md) for parameters, side effects, error
codes and platform restrictions.

| Rust item | Native contract |
| --- | --- |
| [`od_init`](../api/od_init.md), [`od_kernel`](../api/od_kernel.md), [`od_exit`](../api/od_exit.md) | [Session lifecycle](../../guides/session-lifecycle.md). Some calls initialize automatically or terminate the process. |
| [`od_control_get`](../api/od_control_get.md) | Returns `*mut tODControl`. See [control fields](../control/index.md) and [error codes](../constants/errors.md). |
| [`od_parse_cmd_line`](../api/od_parse_cmd_line.md) | Unix takes an argument count and vector. Windows takes a command string and exports [`od_parse_cmd_line_cons`](../api/od_parse_cmd_line_cons.md) for console arguments. |
| [`BOOL`](../types.md) | Compare against zero. The alias is `c_char` on Unix and `c_int` on Windows. |
| [`DIRSEP`](../constants/general.md), [`DIRSEP_STR`](../constants/general.md) | Native separator byte and a reference to its two-byte NUL-terminated form. |

## Safety obligations

Give one component exclusive responsibility for initialization and
shutdown. Serialize all calls, globals, callbacks and access through
returned pointers. Never mix raw access with an active safe `Door`.

Keep buffers and callback targets alive for as long as C uses them.
Respect native sizes, alignment and [calling conventions](../types.md).
Packed Windows fields can be unaligned. Use raw field addresses and
unaligned reads or writes where necessary. Never let a Rust panic unwind
through a C callback.

The [installed library instructions](../../guides/rust.md#installed-libraries)
also apply to `opendoors-sys`. Match the SDK to the target architecture
and runtime.
