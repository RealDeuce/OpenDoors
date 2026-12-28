//go:build !opendoors_system

// Package sources tracks native inputs for the bundled Go binding.
// Cgo alone cannot see changes to includes outside its package directory.
// Keep these files in the module's vendored tree and the build cache key.
// No runtime code reads the FS, so the linker can discard it.
package sources

import "embed"

//go:embed src/*.c src/*.h include/*.h
var files embed.FS

// Keep the optional display inputs in vendored modules as well.
//
//go:embed tools/local-display/bundled third_party/st_console
var displayFiles embed.FS
