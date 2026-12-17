# Audio source archive

The original WAV assets are stored in `source-wav/` and tracked with Git LFS.
They are source masters, not the compressed files intended for the ESP32 flash image.

| File | Bytes | SHA-256 |
| --- | ---: | --- |
| `Cloud.wav` | 26,705,998 | `2047066858E2A495FE8B5F5B361CB4040C08CE154B3D3EDF9C28BB28902BD8EA` |
| `Lake.wav` | 35,946,574 | `074BA6EAC6CD7A17C147A681895509B39697F5FD2F62E9FB7DC1AB191CA117D3` |
| `Meadow.wav` | 43,806,798 | `00E4DC7645F0194CBBF35C9366A071E3E0213D0065DE6664DE7184DDF7DB2631` |
| `Stillbay.wav` | 42,168,398 | `10286E1186B46608F398CD7B3DAFD555451C9FAD63A83CB8E0939B3547A6C0A2` |

Gen 1 uses 48 kHz, 112 kbit/s stereo MP3. Run `python tools/encode_audio.py`
with lameenc 1.9.0 from the project root to regenerate all four playback
copies. This replaces the MP3 files in data/ and leaves the WAV masters intact.
Rebuild LittleFS after audio changes. Check decoded channels and image contents.
