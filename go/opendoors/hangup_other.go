//go:build !unix

package opendoors

func watchHangup() func() { return func() {} }
