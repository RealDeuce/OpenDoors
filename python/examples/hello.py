from opendoors import Door

with Door.from_args(name="Hello", version="1.0", errors="replace") as door:
    door.println(f"Hello, {door.user.name}!")
    door.println("Press any key to return to the BBS.")
    door.read_key()
