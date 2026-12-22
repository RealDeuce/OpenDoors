from opendoors import Door

with Door.from_args(name="Hello", version="1.0", errors="replace") as door:
    door.print("Hello world! This is a very simple OpenDoors program.\n\r")
    door.print("Press any key to return to the BBS!\n\r")
    door.read_key()
