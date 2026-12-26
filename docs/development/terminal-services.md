# Standalone terminals and retained screens

A door can run a local editor, restore the console and start a caller
session in the same process. It can also build a grid in memory and
present it to several destinations. These APIs are available for the
[6.5.0 port trials](roadmap-6.5.md#phase-3-release-criteria).
The existing [session screen](../guides/terminal-screen.md) keeps its
CP437 and PC attribute layout.

| Language | Open a local editor | Allocate a canvas | Present to a session |
| --- | --- | --- | --- |
| C | [od_terminal_open](../reference/api/od_terminal_open.md) | [od_canvas_create](../reference/api/od_canvas_create.md) | [od_canvas_present](../reference/api/od_canvas_present.md) |
| C++ | [local_terminal](../reference/cpp/local_terminal.md) | [canvas](../reference/cpp/canvas.md) | [present](../reference/cpp/door-present.md) |
| Go | [OpenLocalTerminal](../reference/go/OpenLocalTerminal.md) | [NewCanvas](../reference/go/NewCanvas.md) | [Present](../reference/go/Door-Present.md) |
| Rust | [LocalTerminal::open](../reference/rust/LocalTerminal-open.md) | [Canvas::new](../reference/rust/Canvas-new.md) | [present](../reference/rust/Door-present.md) |
| Python | [LocalTerminal](../reference/python/types.md#localterminal) | [Canvas](../reference/python/types.md#canvas) | [present](../reference/python/Door-present.md) |

## Local editor

Open the editor before the first door initialization. It has exclusive
use of the console. There is no caller, operator shortcut handling, drop
file or accounting timer. Poll returns a Unicode character, an extended
key or no complete key yet. Yield between polls in an idle editor.

On Unix the editor uses the controlling terminal, raw mode, UTF-8 input
and the VT alternate screen. It leaves redirected standard streams alone.
The editor recognizes SS3 End (`ESC O F`) even across polls. Ctrl-H
returns Backspace. The original Unix `VERASE` setting determines whether
DEL also returns Backspace. Otherwise DEL is extended Delete. Forward
Delete (`ESC [ 3 ~`) is always extended Delete. Remote session keys
keep their [separate translation rules](../reference/api/od_get_input.md).

On Windows it uses a separate console buffer and restores the previous
buffer and input mode. An unsuccessful open unwinds setup. A process
without a console and DOS builds cannot open an editor.

Close explicitly to check restoration errors before handing off. C++
and Rust also provide scoped cleanup, Python a context manager. In Go
ensure a deferred close runs before session startup. After closing, a new
editor can open. Once a door has started the process cannot open another
editor or start a second door.

```cpp
namespace od = opendoors;
od::canvas frame(80, 24);
frame.put(0, 0, {U'♔', 1, 14, 213, 4});
{
    od::local_terminal editor;
    editor.present(frame, {true, true, false});
    // Run the editor's event loop here.
    editor.close();
}
```

## Retained character cells

Each glyph has a Unicode scalar, a width of one or two cells, a classic
attribute and foreground and background indices. Coordinates start at
zero. The application chooses widths and handles grapheme layout.
Replacing either half of a wide glyph clears the other half. A wide glyph
clipped at the right edge becomes a blank.

Select UTF-8, indexed color and wide output separately according to the
terminal. Wide output requires UTF-8. Without wide support, a two-cell
glyph becomes a question mark and a space. The default uses CP437 with a
question mark for missing characters and PC colors with bright foreground
and background. The Windows backend probes VT rendering on an inactive
buffer. A classic console uses direct cell writes, classic attributes and
single-cell BMP characters, replacing non-BMP scalars with a question mark.

## Checking the effective mode

Query a requested mode for one destination before painting. This uses
the presentation backend of the supplied canvas. It sends no frame and
leaves the last successful projection intact. For a remote ANSI caller
the mode is the application's declaration. The library cannot detect the
emulator's color palette, font or glyph widths.

Classic Windows consoles use PC attributes and one cell per glyph.
With Unicode requested, the fallback handles only the basic multilingual
plane (BMP). Higher scalars become question marks. The VT backend can
send full Unicode scalars, wide glyphs and palette indices. Enable wide
glyphs only with UTF-8.

```cpp
{
    od::local_terminal editor;
    od::canvas_mode requested{true, true, true};
    auto caps = editor.capabilities(frame, requested);
    char32_t king = caps.bmp_only ? U'♔' : U'🨀';
    frame.put(0, 0, {king, 1, 14, 213, 4});
    editor.present(frame, requested);
    editor.close();
}
```

Query [C](../reference/api/od_canvas_capabilities.md),
[C++](../reference/cpp/door-capabilities.md),
[Go](../reference/go/Door-CanvasCapabilities.md),
[Rust](../reference/rust/Door-canvas_capabilities.md) or
[Python](../reference/python/Door-canvas_capabilities.md) before selecting
artwork. Recheck when the destination or requested mode changes.

## Positioning a frame

The origin is a zero-based column and row, each from 0 to 65535.
Only the part inside the viewport is painted. A clipped wide glyph
becomes a blank. Moving the origin repaints the visible cells on this
destination. The application owns any area left behind. An entirely
offscreen frame succeeds without writing.

For example, on a 160 by 48 terminal, center an 80 by 24 frame
without allocating or transmitting padding. The caller and editor
can use different origins for the same canvas.

```cpp
d.present(frame, od::destination::remote, {true, true, false}, {40, 12});
```

Use [positioned presentation in C](../reference/api/od_canvas_present_at.md),
[Go](../reference/go/Door-PresentAt.md) or [Rust](../reference/rust/Door-present_at.md).
Python accepts `origin=(40, 12)` on both presentation methods.

## Shared presentation interface

For an ANSI caller with UTF-8 and indexed color and a visible CP437
operator console, the same frame can be used twice.

```cpp
d.present(frame, od::destination::remote, {true, true, false});
d.present(frame, od::destination::local);
```

Choose only the destinations actually available. The session local
display must be enabled and measurable. Use UTF-8 on a UTF-8 console.
DOS supports the remote ANSI destination. Remote packets retain Telnet
framing. VT packets save and restore the cursor and rendition, suppress
wrapping during painting and leave autowrap enabled. Account for this
when mixing drawing with other cursor controls. Canvas output bypasses
the classic screen buffer and its snapshot operations.

Each destination remembers its own last successful projection. An
unchanged frame sends nothing. Adjacent changes form runs. Size, mode
and [screen generation](../reference/api/od_screen_generation.md) changes
trigger repaint. After a failed write the next presentation repaints
the affected destination. For output outside OpenDoors use
`frame.invalidate(od::destination::local)` or its remote equivalent.

## Port review

The five public clients in `tests/behavior/testdata` exercise the
`editor` and `canvas` cases. The native terminal acceptance test also
checks console restoration, Windows cell readback and a Unix socket
caller alongside a pseudoterminal. Repeat the
[Golf trials](behavior-audit.md#rendering-and-standalone-terminal-trials)
with the game's own frame, console, editor cancellation and launch path.
