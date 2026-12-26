# `Door.User` (Go)

Copy the active caller’s identity and profile.

## Synopsis

```go
func (d *Door) User() (User, error)
```

## Description

Use `Name`, `Alias` and `Location` for Go strings and `Security` for the numeric
access level. `NameBytes()` returns the current encoded name after case conversion and edits.
Inspect the drop file for the original spelling.
BBSDEV fields use UTF-8 independently of the wire encoding. Other legacy fields use
CP437.

For new persistent data use [source identity](Door-LaunchInfo.md).
The opaque session ID preserves existing save keys. A legacy key can depend
on the formatted name and a 16-bit number. Two DOOR32 users named Ada with
accounts 42 and 65578 can share that key. Migrate existing saves deliberately.

## Return value

A `User` snapshot and nil error. Check `ID.Valid()` before using the comparable
`UserID` as a map key. The snapshot survives later calls and shutdown.

## Errors

Malformed UTF-8 in a BBSDEV field reports `ErrEncoding` under strict conversion.
Replacement mode substitutes U+FFFD.

## Example

`d` is the `*opendoors.Door` passed to the `Run` callback.

```go
u, err := d.User()
if err != nil {
    return err
}
if !u.ID.Valid() {
    return d.Println("Guest play")
}
return d.Println("Ranked play")
```

## See also

[`Door.Settings`](Door-Settings.md),
[`Door.System`](Door-System.md),
[`Door.Terminal`](Door-Terminal.md),
[`UserID.Valid`](UserID-Valid.md),
[`User.NameBytes`](User-NameBytes.md),
[`od_get_user_id`](../api/od_get_user_id.md),
[Go errors](index.md#errors)
