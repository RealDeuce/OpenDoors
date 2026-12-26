"""Exercise the controlling terminal independently of all three standard streams."""
import fcntl
import os
import pty
import select
import subprocess
import sys
import termios
import time


def exercise(command, both=False, erase=None, **kwargs):
    master, slave = pty.openpty()
    termios.tcsetwinsize(slave, (24, 80))
    if erase is not None:
        attrs = termios.tcgetattr(slave)
        attrs[6][termios.VERASE] = erase
        termios.tcsetattr(slave, termios.TCSANOW, attrs)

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
                parts = [b"\x1b", b"[A\xc3", b"\xa9"]
                if erase is not None:
                    parts.extend([b"\x1bO", b"F\x7f\x08\x1b[3~"])
                for part in parts:
                    os.write(master, part)
                    time.sleep(0.015)
                while wire.count(b"\x1b[?1049l") < 2 and select.select([master], [], [], 5)[0]:
                    chunk = os.read(master, 4096)
                    if not chunk:
                        break
                    wire += chunk
                if both:
                    assert child.stdin is not None
                    child.stdin.write(b"X")
                    child.stdin.flush()
                    while wire.count(b"\x82Z") < 2 and select.select([master], [], [], 5)[0]:
                        wire += os.read(master, 4096)
                out, err = child.communicate(b"Y" if both else b"X", timeout=5)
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
    trace = exercise(sys.argv[1:], erase=b"\x7f")
    assert trace.count(b"\xc3\xa9") == 2, trace
    assert trace.count(b"\xe2\x99\x94") == 1, trace
    assert trace.count(b"\x1b[1;2H\x1b[0;38;5;213;48;5;4mZ") == 1, trace
    assert trace.count(b"\xc3\xa9Z") == 1, trace
    assert b"\xe4\xb8\x81" not in trace, trace
    trace = exercise([sys.argv[1], "both"], both=True, erase=b"\x08")
    assert trace.count(b"\x82Z") == 2, trace
