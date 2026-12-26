# `ConfigEx.LauncherFlags` (Go)

Inspect portable command-line values.

## Synopsis

```go
func (c ConfigEx) LauncherFlags() LaunchOverrides
```

## Description

Inspect accepted flag values separately from defaults, the caller record
and programmatic overrides. Pointer fields preserve explicit zero values.
Local and drop use the last source choice. A zero node is still an
explicit node. The final connection policy applies during startup.

## Return value

A detached snapshot. Editing it leaves the parser and original config unchanged.

## Errors

Check parse errors first. This method performs no validation or initialization.

## Example

```go
flags := cfg.LauncherFlags()
if flags.Node != nil {
    fmt.Println("Requested node", *flags.Node)
}
```

## See also

[Check for an explicit launcher](LauncherSpecified.md)
