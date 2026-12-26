"""Exercise the controlling terminal independently of all three standard streams."""
import fcntl
import os
import pty
import select
import subprocess
import sys
import termios
import time


def exercise(command, **kwargs):
    master, slave = pty.openpty()
    termios.tcsetwinsize(slave, (24, 80))

    def attach():
        os.setsid()
        fcntl.ioctl(slave, termios.TIOCSCTTY, 0)

    try:
        with subprocess.Popen(command, pass_fds=(slave,), preexec_fn=attach,
                              stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                              stderr=subprocess.PIPE, **kwargs) as child:
            try:
                assert select.select([master], [], [], 5)[0], "no console activity"
                wire = os.read(master, 4096)
                assert wire.startswith(b"\x1b[?1049h"), wire
                for part in (b"\x1b", b"[A\xc3", b"\xa9"):
                    os.write(master, part)
                    time.sleep(0.015)
                while wire.count(b"\x1b[?1049l") < 2 and select.select([master], [], [], 5)[0]:
                    chunk = os.read(master, 4096)
                    if not chunk:
                        break
                    wire += chunk
                out, err = child.communicate(b"X", timeout=5)
                assert child.returncode == 0, (child.returncode, out, err)
                assert wire.count(b"\x1b[?1049l") == 2, wire
                assert b"\x1b[?1049" not in out + err
                return wire
            finally:
                if child.poll() is None:
                    child.kill()
    finally:
        os.close(slave)
        os.close(master)


if __name__ == "__main__":
    subprocess.run([sys.argv[1], "detached"], check=True, start_new_session=True)
    exercise(sys.argv[1:])
