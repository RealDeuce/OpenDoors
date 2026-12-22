# `Door.system` (Python)

Read the BBS identity and current node.

## Synopsis

```python
door.system: SystemInfo
```

## Description

The snapshot contains the BBS name, operator name and actual node selected at startup.
The launcher can override the configured default. Use the live node for per-node
paths. Keep the reservation registry path common to cooperating nodes. BBSDEV names
use UTF-8 even when the terminal uses CP437.

## Return value

A frozen `SystemInfo(name, sysop, node)`.

## Errors

Malformed UTF-8 in a BBSDEV field reports `UnicodeError` under strict conversion.
Replacement mode substitutes U+FFFD. Use the thread and process that entered the
context. Reentry, a closed owner or a different thread raises `OwnershipError`.

## Example

`door` is inside its `with` block.

```python
bbs = door.system
door.println(f"{bbs.name} - node {bbs.node}")
```

## See also

[`Door.user`](Door-user.md),
[`Door`](Door.md),
[Python exceptions](index.md#ownership-and-errors)
