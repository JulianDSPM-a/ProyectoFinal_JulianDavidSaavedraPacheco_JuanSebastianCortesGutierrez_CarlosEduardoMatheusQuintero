FRAME_SIZE = 20
EVENT_NAMES = {1:"boot", 2:"gas_closed", 3:"urgent", 4:"gas_cleared", 5:"rearmed", 6:"cancelled"}
def crc16(data):
    crc = 0xffff
    for value in data:
        crc ^= value << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021 if crc & 0x8000 else crc << 1) & 0xffff
    return crc

def u32(data, start):
    return sum(data[start+i] << (8*i) for i in range(4))

def decode(frame):
    if len(frame) != FRAME_SIZE or frame[0] != 0xa7 or frame[1] != 1:
        raise ValueError("Invalid header")
    if crc16(frame[:18]) != (frame[18] | frame[19] << 8):
        raise ValueError("CRC mismatch")
    if frame[12] > 100 or frame[13] > 4 or frame[2] not in (0,1,2,3,4,5,6):
        raise ValueError("Invalid values")
    flags = frame[3]
    return {"code":frame[2], "seq":u32(frame,4), "uptimeMs":u32(frame,8),
            "level":frame[12], "state":frame[13], "countdown":frame[14], "dropped":frame[15],
            "gas":bool(flags&1), "presence":bool(flags&2), "recentPresence":bool(flags&4),
            "valveClosed":bool(flags&8), "rearmReady":bool(flags&16)}

