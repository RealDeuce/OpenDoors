# `Door.LaunchInfo` (Go)

Read the active launch classification and original account fields.

## Synopsis

```go
func (d *Door) LaunchInfo() (LaunchInfo, error)
```

## Description

The format identifies the drop file. Locality includes explicit local
classification. The original ID is the launcher's key or the account
number when no key was supplied. The number retains its spelling before
projection to the historical 16-bit field. An absent field is empty,
distinct from `"0"`. Names and caller edits do not change these values.

Keep existing save keys until you plan a migration. For example, DOOR32
accounts 42 and 65578 with the same name can share a legacy key. Include
the BBS and format in a new account namespace when appropriate.

## Return value

A snapshot with `Format`, `Local`, `SourceID`, `SourceNumber` and `HasSourceKey`.
The flag distinguishes a launcher key from an account-number fallback.

## Errors

Requires an active session. The binding serializes calls from different goroutines.

## Example

For a door launched either directly or by a drop file, distinguish a
standalone game from a BBS caller playing at the console. This example
uses the import alias `od`. A local connection can have a drop file and
a nonzero node. The decision to rate a game belongs to the application.

```go
func classify(d *od.Door) (string, error) {
    launch, err := d.LaunchInfo()
    if err != nil {
        return "", err
    }
    switch {
    case launch.Local && launch.Format == od.DropNone:
        return "standalone", nil
    case launch.Local:
        return "BBS console", nil
    default:
        return "remote", nil
    }
}
```

## See also

[Legacy user ID](../api/od_get_user_id.md), [Inspected records](../../guides/launcher-options.md#inspecting-a-caller)
