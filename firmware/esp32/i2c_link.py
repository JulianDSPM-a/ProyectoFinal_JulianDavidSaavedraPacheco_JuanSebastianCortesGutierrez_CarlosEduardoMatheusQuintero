"""ESP32 controller for the Zybo's I2C1 target mailbox."""
from protocol import crc16, decode

READ_STATUS = 0x10
READ_EVENT = 0x11
NEXT_BLOCK = 0x12
SET_SESSION = 0x20
ACK_EVENT = 0x21
BLOCK_SIZE = 16
EMPTY_SESSION = bytes(8)


def _sealed_command(opcode, body):
    packet = bytes((opcode,)) + body
    crc = crc16(packet)
    return packet + bytes((crc & 255, crc >> 8))


class ZyboLink:
    def __init__(self, bus, address, wait_ms):
        self.bus = bus
        self.address = address
        self.wait_ms = wait_ms
        self.request_id = 0

    def _write(self, packet):
        if self.bus.writeto(self.address, packet) != len(packet):
            raise OSError("I2C: la Zybo no confirmó el comando completo")

    def _read(self, opcode):
        self.request_id = (self.request_id + 1) & 255
        self._write(bytes((opcode, self.request_id)))
        self.wait_ms(2)
        first = self.bus.readfrom(self.address, BLOCK_SIZE)
        self._write(bytes((NEXT_BLOCK, self.request_id)))
        self.wait_ms(2)
        packet = first + self.bus.readfrom(self.address, BLOCK_SIZE)

        if (len(packet) != 2 * BLOCK_SIZE or packet[0] != opcode or
                packet[1] != self.request_id or crc16(packet[:30]) != (packet[30] | packet[31] << 8)):
            raise ValueError("I2C: respuesta desfasada o CRC incorrecto")
        return packet[2:10], decode(packet[10:30])

    def telemetry(self):
        session, frame = self._read(READ_STATUS)
        if frame["code"] != 0:
            raise ValueError("I2C: se esperaba telemetría")
        return session, frame

    def establish_session(self, session):
        if len(session) != 8 or session == EMPTY_SESSION:
            raise ValueError("I2C: identificador de sesión inválido")
        self._write(_sealed_command(SET_SESSION, session))

    def receive_event(self, expected_session, journal):
        session, event = self._read(READ_EVENT)
        if session != expected_session or session == EMPTY_SESSION:
            raise ValueError("I2C: la sesión de la Zybo cambió durante la consulta")
        if event["code"] == 0 or not journal.accept(event):
            return
        sequence = event["seq"].to_bytes(4, "little")
        self._write(_sealed_command(ACK_EVENT, session + sequence))
