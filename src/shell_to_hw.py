import argparse
import sys

import serial

from packet import ControlByte, build_packet, parse_packet, read_packet


def main(IO_path: str, binary_path: str) -> int:
    print(f"Loading {binary_path} onto machine at {IO_path}", flush=True)
    # pyserial defaults: 9600 baud, 8N1.
    with open(binary_path, "rb") as binary, serial.Serial(IO_path) as connection:
        connection.write(build_packet(binary.read()))
        if connection.read(1) != bytes([ControlByte.ACK]):
            print("Failed to write binary to hardware")
            return -1

        while True:
            cmd, payload = parse_packet(read_packet(connection))
            if cmd == ControlByte.NAK:
                print("Parsing failed!")
                return -1
            elif cmd == ControlByte.EOT:
                return payload[0]
            elif cmd == ControlByte.SOH:
                sys.stdout.buffer.write(payload)
                sys.stdout.buffer.flush()
            elif cmd == ControlByte.ENQ:
                connection.write(build_packet(input("").encode()))
                ack_cmd, _ = parse_packet(read_packet(connection))
                if ack_cmd != ControlByte.ACK:
                    print("write not acknowledged")
                    return -1



if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Script, connecting to hardware, loading my binary, and forwarding IO")
    parser.add_argument("IO_path", help="Path to the serial connection to hardware")
    parser.add_argument("binary", help="Binary file, build from a .dasm file for a CPU designed to run Derek's ISA")

    args = parser.parse_args()

    sys.exit(main(args.IO_path, args.binary))
