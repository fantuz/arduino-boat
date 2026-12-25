"""Read the same Mega pin constants that the v0.5 Arduino sketch includes."""
from dataclasses import dataclass, fields
from hashlib import sha256
from pathlib import Path
import re

SKETCH = Path(__file__).resolve().parents[1] / "examples" / "WindBridge05"
HEADER = SKETCH / "Pins.h"


@dataclass(frozen=True)
class Pins:
    encoderA: str
    encoderB: str
    pageButton: str
    manualDE: str
    service: str
    cups: str
    lcdRS: str
    lcdWR: str
    lcdCS: str
    lcdReset: str
    canCS: str

    @property
    def serviceAlias(self):
        return "D" + str(54 + int(self.service[1:]))

    @property
    def manualNumber(self):
        return self.manualDE[1:]

    @property
    def code(self):
        # Stable across edits unrelated to wiring, including comments and packing.
        labels = ",".join(f"{k}={v}" for k, v in vars(self).items())
        return sha256(labels.encode("ascii")).hexdigest()[:8].upper()

    @classmethod
    def read(cls, header=HEADER):
        # This is deliberately a small data format, never an evaluator for C++.
        text = re.sub(r"/\*.*?\*/|//[^\n]*", "", header.read_text(encoding="utf-8"), flags=re.S)
        names = {f.name for f in fields(cls)}
        used, labels = {}, {}
        for line in text.splitlines():
            if not re.match(r"\s*constexpr\s+uint8_t\s+\w+\s*=", line):
                continue
            match = re.fullmatch(r"\s*constexpr\s+uint8_t\s+(\w+)\s*=\s*([1-9]\d*)\s*;\s*", line)
            if not match:
                raise ValueError(f"One decimal pin per line required in {header.name}: {line}")
            name, value = match.groups()
            if name not in names or name in labels:
                raise ValueError(f"Unexpected or repeated pin role {name}")
            pin = int(value)
            if pin in used:
                raise ValueError(f"D{pin} assigned to both {used[pin]} and {name}")
            used[pin] = name
            if name in ("cups", "service"):
                if not 54 <= pin <= 69:
                    raise ValueError(f"{name} requires a Mega analog header alias from 54 to 69")
                labels[name] = f"A{pin - 54}"
            else:
                if name in ("encoderA", "encoderB") and pin not in (2, 3, 18, 19):
                    raise ValueError(f"{name} needs an available external interrupt")
                if not (2 <= pin <= 12 or pin in (18, 19) or 38 <= pin <= 49
                        or (name == "canCS" and pin == 53)):
                    raise ValueError(f"D{pin} unavailable for {name} on this Mega panel")
                labels[name] = f"D{pin}"
        if names != labels.keys():
            raise ValueError(f"Missing pins in {header.name}: {sorted(names - labels.keys())}")
        return cls(**labels)
