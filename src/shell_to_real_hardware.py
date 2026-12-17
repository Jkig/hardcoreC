import argparse
from enum import IntEnum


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
    if cmd == ControlByte.SOH:
        if not payload:
            print("Hardware sent us a write with no data")
            return ControlByte.NAK, b""
    return cmd, bytes(payload)

def main(IO_path: str, binary_path: str) -> None:
    print(f"Loading {binary_path} onto machine at {IO_path}")
    '''
    # Establish connection to this serial port

    send_bytes(connection_to_hw, build_packet(the binary at binary_path))
    response = read(connection_to_hw)
    if response != ControlByte.ACK:
        print("Failed to write binary to hardware")
        return -1
    '''

    while True:
        # now the communication is established, comments are less clear than python code IMO
        full_msg = read(connection_to_hw)
        cmd, payload = parse_packet(full_msg)
        if cmd == ControlByte.NAK:
            print("Parsing failed!")
            return -1
        elif cmd == ControlByte.EOT:
            # TODO: There is status to return
            return 0
        elif cmd == ControlByte.SOH:
            print(payload)
        elif cmd == ControlByte.ENQ:
            user_input = input("")
            write(connection_to_hw, connection_to_hw)
            read(connection_to_hw)
            ack_cmd, payload = parse_packet(full_msg)
            if ack_cmd != ControlByte.ACK:
                print("write not acknowledged")
                return -1



if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Script, connecting to hardware, loading my binary, and forwarding IO")
    parser.add_argument("IO_path", help="Path to the serial connection to hardware")
    parser.add_argument("binary", help="Binary file, build from a .dasm file for a CPU designed to run Derek's ISA")

    args = parser.parse_args()

    main(args.IO_path, args.binary)
