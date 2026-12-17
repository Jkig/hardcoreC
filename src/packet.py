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
    payload = parse_payload(packet[:1] + packet[2:])
    if payload is None:
        return ControlByte.NAK, b""
    if cmd == ControlByte.EOT and not payload:
        return ControlByte.NAK, b""
    if cmd == ControlByte.SOH and not payload:
        print("Hardware sent us a write with no data")
        return ControlByte.NAK, b""
    return cmd, payload

def parse_payload(packet: bytes) -> bytes | None:
    if len(packet) < 2 or packet[0] != ControlByte.STX or packet[-1] != ControlByte.ETX:
        return None
    payload = bytearray()
    i = 1
    while i < len(packet) - 1:
        byte = packet[i]
        if byte == ControlByte.ESC:
            i += 1
            if i >= len(packet) - 1 or packet[i] not in CONTROL_BYTES:
                return None
            byte = packet[i]
        elif byte in CONTROL_BYTES:
            return None
        payload.append(byte)
        i += 1
    return bytes(payload)

def read_packet(connection, has_command=True) -> bytes:
    packet = bytearray()
    escaped = False
    while True:
        byte = connection.read(1)
        if not byte:
            raise EOFError("Serial connection closed while reading a packet")
        packet.extend(byte)
        if len(packet) > 1 + has_command and byte[0] == ControlByte.ETX and not escaped:
            return bytes(packet)
        if len(packet) > 1 + has_command:
            escaped = byte[0] == ControlByte.ESC and not escaped

