import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'firmware' / 'esp32'))
from i2c_link import ZyboLink
from journal import Journal
from protocol import crc16, decode


def wire_frame(code=3, sequence=42):
    frame = bytearray(20)
    frame[:4] = bytes([0xa7, 1, code, 13])
    frame[4:8] = sequence.to_bytes(4, 'little')
    frame[8:12] = (30000).to_bytes(4, 'little')
    frame[12:14] = bytes([66, 3])
    frame[18:] = crc16(frame[:18]).to_bytes(2, 'little')
    return frame


class FakeBus:
    def __init__(self):
        self.writes = []
        self.session = b'12345678'
        self.bad_crc = False
        self.before_ack = None

    def writeto(self, address, data):
        assert address == 0x42
        self.writes.append(data)
        if data[0] == 0x21 and self.before_ack:
            self.before_ack()
        return len(data)

    def readfrom(self, address, size):
        assert address == 0x42 and size == 16
        command = self.writes[-1]
        if command[0] in (0x10, 0x11):
            frame = wire_frame(0 if command[0] == 0x10 else 3)
            payload = command + self.session + frame
            checksum = crc16(payload) ^ int(self.bad_crc)
            self.packet = payload + checksum.to_bytes(2, 'little')
            return self.packet[:16]
        assert command == bytes([0x12, self.packet[1]])
        return self.packet[16:]


class FirmwareTests(unittest.TestCase):
    def event(self, seq=1, uptime=100):
        return dict(seq=seq, uptimeMs=uptime, code=1, gas=False)

    def test_wire(self):
        frame = wire_frame()
        event = decode(frame)
        self.assertTrue(event['gas'])
        self.assertTrue(event['valveClosed'])
        self.assertEqual(event['seq'], 42)
        frame[12] ^= 1
        with self.assertRaises(ValueError):
            decode(frame)

    def test_corrupt_new_slot_falls_back(self):
        with tempfile.TemporaryDirectory() as directory:
            prefix = directory + '/e'
            journal = Journal(prefix)
            journal.begin_session('one')
            journal.accept(self.event())
            journal.accept(self.event(2, 200))
            Path(prefix + '0.json').write_text('{broken')
            self.assertEqual(Journal(prefix).state['lastSeq'], 1)

    def test_queue_backpressure(self):
        with tempfile.TemporaryDirectory() as directory:
            journal = Journal(directory + '/e')
            journal.begin_session('one')
            for n in range(1, 65):
                self.assertTrue(journal.accept(self.event(n, n * 100)))
            self.assertFalse(journal.accept(self.event(65, 6500)))
            self.assertEqual(journal.state['lastSeq'], 64)

    def test_explicit_session_preserves_queue_across_reboots(self):
        with tempfile.TemporaryDirectory() as directory:
            prefix = directory + '/e'
            journal = Journal(prefix)
            journal.begin_session('epoch1')
            journal.accept(self.event())
            journal = Journal(prefix)
            journal.begin_session('epoch1')
            journal.accept(self.event())
            journal.begin_session('epoch2')
            journal.accept(self.event())
            self.assertEqual([e['id'] for e in journal.state['queue']], ['epoch1_1', 'epoch2_1'])

    def test_controller_polls_and_acks_only_after_durable_write(self):
        with tempfile.TemporaryDirectory() as directory:
            prefix = directory + '/e'
            journal = Journal(prefix)
            bus = FakeBus()
            link = ZyboLink(bus, 0x42, lambda _: None)
            session, frame = link.telemetry()
            self.assertEqual(frame['code'], 0)
            link.establish_session(session)
            self.assertEqual(bus.writes[-1][:9], b'\x20' + session)
            journal.begin_session(session.hex())
            bus.before_ack = lambda: self.assertEqual(Journal(prefix).state['lastSeq'], 42)
            link.receive_event(session, journal)
            expected = b'\x21' + session + (42).to_bytes(4, 'little')
            self.assertEqual(bus.writes[-1], expected + crc16(expected).to_bytes(2, 'little'))
            link.receive_event(session, journal)
            self.assertEqual(len(journal.state['queue']), 1)

    def test_controller_drops_corrupt_or_foreign_session_without_ack(self):
        with tempfile.TemporaryDirectory() as directory:
            journal = Journal(directory + '/e')
            journal.begin_session('one')
            bus = FakeBus()
            link = ZyboLink(bus, 0x42, lambda _: None)
            with self.assertRaises(ValueError):
                link.receive_event(b'different-session', journal)
            bus.bad_crc = True
            with self.assertRaises(ValueError):
                link.receive_event(bus.session, journal)
            self.assertFalse(any(packet[0] == 0x21 for packet in bus.writes))
            self.assertEqual(journal.state['queue'], [])


if __name__ == '__main__':
    unittest.main()
