"""Two 32-byte config slots in a bytearray. No addresses or device I/O."""
from struct import pack, unpack_from
from zlib import crc32


def encode(generation, bow, tau, gate, period):
    if not (0 <= bow < 3600 and 0 <= tau <= 10000 and 0 <= gate <= 200
            and period in (250, 500, 1000)):
        raise ValueError("Invalid settings")
    body = pack("<4sBB2xI4H7x", b"BWCF", 1, 8, generation, bow, tau, gate, period)
    return body + pack("<IB", crc32(body), 0xa5)


def decode(slot):
    if len(slot) != 32 or slot[31] != 0xa5:
        return None
    fields = unpack_from("<I4H", slot, 8)
    try:
        # Exact re-encoding checks magic, version, lengths, reserved bytes and CRC.
        return fields if encode(*fields) == slot else None
    except ValueError:
        return None


def active(a, b):
    """Return 0 or 1 for a usable slot, None for no unambiguous choice."""
    x, y = decode(a), decode(b)
    if x is None:
        return None if y is None else 1
    if y is None:
        return 0
    diff = (y[0] - x[0]) & 0xffffffff
    return {1: 1, 0xffffffff: 0}.get(diff)


def save_steps(slots, settings):
    """Yield images of both slots after each changed byte, including commit."""
    for slot in slots:
        if slot[31] == 0xa5 and slot[:4] == b"BWCF" and slot[4] != 1:
            raise ValueError("Unsupported schema")
    old = active(*slots)
    if old is None:
        if slots != (b"\xff" * 32,) * 2:
            raise ValueError("Inspect ambiguous or damaged configuration")
        target, generation = 0, 0
    else:
        previous = decode(slots[old])
        if previous[1:] == settings:
            return
        target, generation = 1 - old, (previous[0] + 1) & 0xffffffff
    image = encode(generation, *settings)
    data = list(map(bytearray, slots))
    for i, b in [(31, 0), *enumerate(image)]:
        if data[target][i] != b:
            data[target][i] = b
            yield tuple(map(bytes, data))
