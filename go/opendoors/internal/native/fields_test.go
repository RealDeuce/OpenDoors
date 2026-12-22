package native

import "testing"

// Each writable setting must have its own storage, even after the C
// preprocessor expands compatibility aliases in the field descriptors.
func TestUniqueControlOffsets(t *testing.T) {
	names := make(map[int]string)
	for name, field := range fields {
		if other, ok := names[field.Offset]; ok {
			t.Errorf("%s and %s both write control offset %d", name, other, field.Offset)
		}
		names[field.Offset] = name
	}
}
