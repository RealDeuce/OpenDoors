# `LauncherSpecified` (Go)

Check for an explicit launcher option.

## Synopsis

```go
func LauncherSpecified(fs *flag.FlagSet) bool
```

## Description

Use after a successful parse on the flag set registered with
`Config` or `ConfigEx`. The local, node, drop, handle and socket options
count, including short aliases and `--local=false`. Time, display and
application options alone leave the decision to the game. Check
positional arguments independently. A local BBS caller can still have a
drop record.

## Return value

True when any launcher option was supplied.

## Errors

Pass the same non-nil flag set used for parsing.

## Example

```go
if fs.NArg() == 0 && !od.LauncherSpecified(fs) {
    cfg.Local = true
}
```

## See also

[Inspect parsed flags](ConfigEx-LauncherFlags.md)
