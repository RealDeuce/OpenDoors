# Standalone terminals and retained screens

BBSGolf32 opens a local editor before deciding whether to start a caller
session. It also draws a full screen with an indexed palette and occasional
Unicode symbols. These are separate design questions. Neither needs to
change the storage layout of the current [session screen](../guides/terminal-screen.md).

## Shared presentation interface

Golf's [cell output](../reference/cpp/door-write_cells.md) can represent
one CP437 byte and one classic attribute per cell. Its enhanced 80×24
frame also has a Unicode scalar and independent foreground and background
palette indices. The remote raw writer solved double encoding. Golf still
owns the local Unix and Windows rendering paths.

Prototype a grid that can be populated without opening a terminal or a
door. Present it explicitly to a session or to a standalone terminal.
Let the application invalidate a destination after drawing outside the
grid. Test the same frame on both destinations, including a switch from
indexed colors to classic attributes. Invalidating the local display
should leave the remote frame intact.

## Local editor

An editor needs exclusive keyboard and display ownership for a bounded
period. It has no caller, connection, accounting timer or drop file.
A separate object should own the original input mode, output mode, active
screen buffer, cursor visibility and decoder state. Opening and closing it
must leave the one permitted door initialization available.

* Refuse concurrent access to the same console, including an overlapping
  caller session. A failed open must undo each completed setup step.
* On Unix use a controlling terminal explicitly and leave redirected stdio
  alone. On Windows save the original input and output handles and modes,
  select the editor buffer and restore the original buffer before closing
  owned handles. Do not adopt the BBS socket.
* Use the same key decoding and display cell rules as a session. Operator
  hotkeys, logging and time adjustments belong to the door session.
* A C handle needs an explicit close operation. C++ and Rust can own it in
  a scope. Go can defer close and Python can use a context manager. All
  five must surface restoration failures on explicit close.

Before offering this API, demonstrate open, cancellation, failed setup,
close, reopen and subsequent normal door startup in a pseudoterminal and
a Windows console. Check the exact restored settings and handle ownership.
The existing single-session guard should stay in place.

## Retained character cells

An application-owned grid could contain Unicode text, cell width and
foreground and background colors. Keep separate last-presented grids for
each destination. The same logical frame can require different bytes at
the two ends of a call.

1. Measure the destination and select representable glyphs and colors.
   For classic output, use the CP437 mapping and the 16-color attribute
   model. Negotiate richer capabilities explicitly. A UTF-8 transport
   alone does not imply indexed color or reliable wide-character support.
2. Compare the projected cells with the last successful frame. Coalesce
   adjacent changes with compatible attributes. Include both halves of a
   wide character when either changes. Clip only at cell boundaries.
3. Send runs through the destination's encoder once. Retain Telnet framing
   even when a remote run is already UTF-8. Track accepted bytes on partial
   writes and invalidate the affected area after failure.
4. Repaint after resize, palette or encoding changes, console replacement,
   or unrelated direct output. Protect the last column against unintended
   wrapping. Define whether the renderer or application owns the cursor.

Test an unchanged frame, a one-cell edit, a removed wide character, clipping,
palette changes, interruption and resumption. Compare local and remote
results independently, including a CP437-only operator watching a UTF-8
caller. A trace of intended bytes cannot establish Windows console behavior.

## Port review

Both proposals remain open for the [6.5.0 review](roadmap-6.5.md#phase-3-release-criteria).
Use the [Golf scenarios](behavior-audit.md#phase-3-feedback-from-bbsgolf32)
to evaluate target-specific prototypes before choosing public types.
The renderer can be tried in a caller session independently of the local
terminal. The terminal can be tested for safe handoff to a caller session
without implementing a full editor.
