import binascii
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

    for case, data in cases:
        references = (
            ("CRC-8/SMBUS", polynomial_remainder(data, 8, 0x07)),
            ("CRC-16/XMODEM", binascii.crc_hqx(data, 0)),
            ("CRC-16/UMTS", polynomial_remainder(data, 16, 0x8005)),
            ("CRC-32/MPEG-2", crc32_mpeg2(data)),
        )
        result = subprocess.run(
            [executable, data.hex()], stdout=subprocess.PIPE, text=True, check=True,
        )
        rows = result.stdout.splitlines()
        if len(rows) != len(references):
            raise AssertionError(f"{case}: unexpected output {result.stdout!r}")

        for (algorithm, expected), row in zip(references, rows):
            full, continued = (int(value, 16) for value in row.split())
            if (full, continued) != (expected, expected):
                raise AssertionError(
                    f"{algorithm}, {case}: expected 0x{expected:08x}, "
                    f"one-shot 0x{full:08x}, split 0x{continued:08x}"
                )

    print(f"Four CRC variants matched Python on {len(cases)} inputs, one-shot and split")


if __name__ == "__main__":
    main(sys.argv[1])
