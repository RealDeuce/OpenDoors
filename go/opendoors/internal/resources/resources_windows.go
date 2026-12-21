//go:build !opendoors_system

// Package resources links the original OpenDoors menus, dialogs, toolbar
// and icons into a bundled Windows executable. The DLL has its own copy.
// Regenerate the resource-only COFF objects with go/tools/resources.py.
package resources
