"""Run from project root with lameenc 1.9.0. Only data/*.mp3 are replaced."""
from pathlib import Path
import wave

import lameenc


def encode(path):
    encoder = lameenc.Encoder()
    with wave.open(str(path), "rb") as src:
        assert (src.getframerate(), src.getnchannels(), src.getsampwidth()) == (48000, 2, 2)
        encoder.set_in_sample_rate(48000)
        encoder.set_out_sample_rate(48000)
        encoder.set_channels(2)
        encoder.set_bit_rate(112)
        encoder.set_quality(2)
        out = bytearray()
        while pcm := src.readframes(48000):
            out.extend(encoder.encode(pcm))
        out.extend(encoder.flush())
        assert abs(len(out) - src.getnframes() / 48000 * 14000) < 4096
        assert (out[3] >> 6) != 3
        return out


if __name__ == "__main__":
    tracks = {name.lower(): encode(Path("audio/source-wav", name + ".wav"))
              for name in ("Cloud", "Lake", "Meadow", "Stillbay")}
    assert sum(map(len, tracks.values())) < 0xBE0000 - 512 * 1024
    for name, data in tracks.items():
        Path("data", name + ".mp3").write_bytes(data)
        print(name, len(data))
