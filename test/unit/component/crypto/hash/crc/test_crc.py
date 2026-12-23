import binascii
import re
import subprocess
import sys


def reverse_bits(value, width):
    return int(f"{value:0{width}b}"[::-1], 2)


REVERSED_BYTES = bytes(reverse_bits(byte, 8) for byte in range(256))


def crc32_mpeg2(data):
    reflected = binascii.crc32(data.translate(REVERSED_BYTES))
    return reverse_bits(reflected ^ 0xFFFFFFFF, 32)


def polynomial_remainder(data, width, polynomial):
    dividend = int.from_bytes(data, "big") << width
    divisor = (1 << width) | polynomial
    while dividend.bit_length() > width:
        dividend ^= divisor << (dividend.bit_length() - width - 1)
    return dividend


METRIC_RE = re.compile(
    r"^@VT METRIC suite=crc_unit case=(\d+) key=([a-z0-9_]+) val=([0-9a-fA-F]+)_([0-9a-fA-F]+)$"
)


def main(executable):
    if crc32_mpeg2(b"123456789") != 0x0376E6E7:
        raise AssertionError("Python CRC-32/MPEG-2 check vector mismatch")

    cases = (
        ("empty", b""),
        ("check vector", b"123456789"),
        ("bit 7 set", b"\x80"),
        ("all bits set", b"\xff"),
        ("mixed binary", b"\x80\x00\xff\x7f"),
        ("all byte values", bytes(range(256))),
    )

    result = subprocess.run(
        [executable, "--run", "crc_unit"], stdout=subprocess.PIPE, text=True, check=True,
    )

    observed = {}
    for line in result.stdout.splitlines():
        m = METRIC_RE.match(line.strip())
        if m:
            case_idx = int(m.group(1))
            alg_key = m.group(2)
            full = int(m.group(3), 16)
            continued = int(m.group(4), 16)
            observed[(case_idx, alg_key)] = (full, continued)

    for case_idx, (case, data) in enumerate(cases):
        references = (
            ("crc8_ccitt", "CRC-8/SMBUS", polynomial_remainder(data, 8, 0x07)),
            ("crc16_ccitt", "CRC-16/XMODEM", binascii.crc_hqx(data, 0)),
            ("crc16_ibm", "CRC-16/UMTS", polynomial_remainder(data, 16, 0x8005)),
            ("crc32_mpeg2", "CRC-32/MPEG-2", crc32_mpeg2(data)),
        )
        for alg_key, alg_label, expected in references:
            pair = observed.get((case_idx, alg_key))
            if pair is None:
                raise AssertionError(f"{alg_label}, {case}: missing @VT METRIC output\n{result.stdout}")
            full, continued = pair
            if (full, continued) != (expected, expected):
                raise AssertionError(
                    f"{alg_label}, {case}: expected 0x{expected:08x}, "
                    f"one-shot 0x{full:08x}, split 0x{continued:08x}"
                )

    print(f"Four CRC variants matched Python on {len(cases)} inputs, one-shot and split")


if __name__ == "__main__":
    main(sys.argv[1])
