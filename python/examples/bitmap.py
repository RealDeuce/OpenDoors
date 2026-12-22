"""Draw a local indexed image until a key, close event or timeout."""
from datetime import timedelta
from opendoors import Door, Unsupported

with Door.from_args(name="Bitmap") as door:
    try:
        with door.bitmap(160, 100, 4, aspect_ratio=(4, 3)) as bitmap:
            palette = [(16, 31, 58), (22, 111, 138), (239, 177, 74), (251, 237, 198)]
            pixels = bytes((x // 10 + y // 10) % 4 for y in range(100) for x in range(160))
            bitmap.set_pointer_visible(False)
            bitmap.present(pixels, 160, palette)
            deadline = door.elapsed + timedelta(seconds=5)
            while event := bitmap.wait(until=deadline):
                if event.kind in ("key", "close"):
                    break
    except Unsupported:
        door.println("Operator graphics unavailable.")
    else:
        door.println("Text display restored.")
