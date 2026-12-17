import argparse
import os
import pty
import select
import subprocess
import tempfile
import tty

from packet import ControlByte, build_packet, parse_payload, read_packet


def send(connection, cmd, payload=b""):
    packet = build_packet(payload)
    packet = memoryview(packet[:1] + bytes([cmd]) + packet[1:])
    while packet:
        packet = packet[connection.write(packet):]


def forward_io(connection, process, notify_read):
    streams = [process.stdout.fileno(), notify_read]
    while streams:
        ready, _, _ = select.select(streams, [], [])
        # Drain output before handling an input request.
        if process.stdout.fileno() in ready:
            output = os.read(process.stdout.fileno(), 4096)
            if output:
                send(connection, ControlByte.SOH, output)
                if notify_read in ready and select.select([process.stdout], [], [], 0)[0]:
                    continue
            else:
                streams.remove(process.stdout.fileno())
        if notify_read in ready:
            if not os.read(notify_read, 1):
                streams.remove(notify_read)
                continue
            send(connection, ControlByte.ENQ)
            user_input = parse_payload(read_packet(connection, has_command=False))
            if user_input is None:
                send(connection, ControlByte.NAK)
                return
            process.stdin.write(user_input + b"\n")
            process.stdin.flush()
            send(connection, ControlByte.ACK)
    status = process.wait()
    send(connection, ControlByte.EOT, bytes([status if status >= 0 else 128 - status]))


def main(processor):
    master, slave = pty.openpty()
    tty.setraw(slave)
    print(f"Connect shell_to_hw.py to {os.ttyname(slave)}", flush=True)
    with os.fdopen(master, "r+b", buffering=0) as connection, tempfile.NamedTemporaryFile() as binary:
        payload = parse_payload(read_packet(connection, has_command=False))
        if payload is None:
            connection.write(bytes([ControlByte.NAK]))
            return
        binary.write(payload)
        binary.flush()

        notify_read, notify_write = os.pipe()
        env = os.environ.copy()
        env["PROCESSOR_INPUT_NOTIFY_FD"] = str(notify_write)
        try:
            process = subprocess.Popen([processor, binary.name], stdin=subprocess.PIPE,
                                       stdout=subprocess.PIPE, pass_fds=(notify_write,), env=env)
        except OSError:
            os.close(notify_read)
            connection.write(bytes([ControlByte.NAK]))
            raise
        finally:
            os.close(notify_write)
        connection.write(bytes([ControlByte.ACK]))
        try:
            forward_io(connection, process, notify_read)
        finally:
            os.close(notify_read)
            if process.poll() is None:
                process.terminate()
                process.wait()
            process.stdin.close()
            process.stdout.close()
    os.close(slave)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Run the processor as a serial device")
    parser.add_argument("processor", help="Path to the processor executable")
    main(parser.parse_args().processor)
