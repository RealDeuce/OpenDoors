# `Door.from_namespace` (Python)

Configure a session from an application-owned argument parser.

## Synopsis

```python
Door.from_namespace(opts: argparse.Namespace, **options) -> Door
```

## Description

Register the launcher options with [add_arguments](types.md#add_arguments)
and pass the resulting namespace. Other application options stay in the
namespace. As with [from_args](Door-from_args.md), program defaults yield to
launcher choices and explicit overrides take priority. The namespace is
unchanged. Use the same keywords as from_args. AsyncDoor.from_namespace
accepts the same arguments.

## Return value

An unopened context manager. No worker starts until context entry.

## Errors

Invalid launch settings raise ValueError. The application controls how to report them.

## Example

```python
import argparse
from opendoors import Door, add_arguments

parser = argparse.ArgumentParser(allow_abbrev=False)
parser.add_argument("--maintain", action="store_true")
add_arguments(parser)
args = parser.parse_args()
if args.maintain:
    rebuild_scores()
else:
    try:
        config = Door.from_namespace(args, name="Quiz")
    except ValueError as exc:
        parser.error(str(exc))
    with config as door:
        door.println("Welcome!")
```

## See also

[Launcher flags](../../guides/launcher-options.md)
