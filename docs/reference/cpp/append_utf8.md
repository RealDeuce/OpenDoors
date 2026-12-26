# `opendoors::append_utf8` (C++20)

Append one Unicode scalar to a byte string.

## Synopsis

```cpp
void append_utf8(std::string& text, char32_t scalar);
```

## Description

Use this helper when constructing a UTF-8 frame before [raw output](door-write_raw.md). The scalar may need one to four bytes. NUL is a valid scalar. No session is required.

## Return value

No value.

## Errors

A surrogate or a value above U+10FFFF throws `errc::encoding` and leaves the string unchanged.

## Example

```cpp
std::string frame;
opendoors::append_utf8(frame, U'雪');
```

## See also

[Encode CP437](encode_cp437.md)
