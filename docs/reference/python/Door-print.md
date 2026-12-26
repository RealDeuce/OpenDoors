# `Door.print` (Python)

Display literal text on both screens without appending a newline.

## Synopsis

```python
door.print(text: str, *, fg: Color | None = None, bg: Color = Color.BLACK) -> None
```

## Description

Supply a foreground to use temporary colors, for example
`door.println("100%", fg=Color.YELLOW)`. The background defaults to black.
Percent signs and color markup pass through literally. Control characters
still have their terminal effects. The previous text attribute is restored
after the write. If it was unknown, the library selects light gray on black
(attribute 7). Monochrome and plain callers receive just the text.

Pass a Python `str`. Use an f-string to insert values. The binding keeps any newline
characters already present. The next write continues at the resulting cursor position.

Percent signs and backticks in the result are literal. Control characters retain their
terminal effects. Text becomes CP437 screen cells. The native library performs any
UTF-8 wire conversion. Success cannot confirm delivery to the peer.

## Return value

Returns `None` on success.

## Errors

An explicit nonblack background requires a foreground.
In strict mode, text outside CP437 reports `UnicodeError` before any part of this
display block is sent. Replacement mode writes `?` for each unavailable glyph. An
operation that triggers native shutdown reports `SessionEnded`.

## Example

`door` is inside its `with` block.

```python
door.print("Continue? [YN] ")
choice = door.answer("YN")
```

## See also

[`Door.println`](Door-println.md),
[`Door.write_encoded`](Door-write_encoded.md),
[`Door.set_color`](Door-set_color.md),
[`od_disp`](../api/od_disp.md),
[Python exceptions](index.md#ownership-and-errors)
