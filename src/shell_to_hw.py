import argparse
import sys
from enum import IntEnum

import serial


class ControlByte(IntEnum):
    SOH = 0x01  # Start of Heading (hardware is about to give an output to the user)
    STX = 0x02  # Start of Text
    ETX = 0x03  # End of Text
    EOT = 0x04  # End of Transmission
    ENQ = 0x05  # Enquiry (give me some data (the hardware is trying to read input form user))
    ACK = 0x06  # Acknowledge (Success)
    NAK = 0x15  # Negative Acknowledge (Request Retry)
    ESC = 0x1B  # Escape


CONTROL_BYTES = {byte.value for byte in ControlByte}

def build_packet(payload: bytes) -> bytes:
    # I would add a CRC or FEC in reality
    escaped = bytearray()
    for byte in payload:
        if byte in CONTROL_BYTES:
            escaped.append(ControlByte.ESC)
        escaped.append(byte)
    return bytes([ControlByte.STX]) + escaped + bytes([ControlByte.ETX])

def parse_packet(packet: bytes) -> tuple[ControlByte, bytes]:
    # Structured as STX, cmd, payload(optional), ETX.
    if len(packet) < 3 or packet[0] != ControlByte.STX or packet[-1] != ControlByte.ETX:
        return ControlByte.NAK, b""
    if packet[1] not in (ControlByte.SOH, ControlByte.ENQ, ControlByte.EOT, ControlByte.ACK, ControlByte.NAK):
        return ControlByte.NAK, b""
    cmd = ControlByte(packet[1])
    payload = bytearray()
    i = 2
    while i < len(packet) - 1:
        byte = packet[i]
        if byte == ControlByte.ESC:
            i += 1
            if i >= len(packet) - 1 or packet[i] not in CONTROL_BYTES:
                return ControlByte.NAK, b""
            byte = packet[i]
        elif byte in CONTROL_BYTES:
            return ControlByte.NAK, b""
        payload.append(byte)
        i += 1
    if cmd == ControlByte.EOT and not payload:
        return ControlByte.NAK, b""
    if cmd == ControlByte.SOH and not payload:
        print("Hardware sent us a write with no data")
        return ControlByte.NAK, b""
    return cmd, bytes(payload)

def read_packet(connection) -> bytes:
    packet = bytearray()
    escaped = False
    while True:
        byte = connection.read(1)
        if not byte:
            raise EOFError("Serial connection closed while reading a packet")
        packet.extend(byte)
        if len(packet) > 2 and byte[0] == ControlByte.ETX and not escaped:
            return bytes(packet)
        if len(packet) > 2:
            escaped = byte[0] == ControlByte.ESC and not escaped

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
