# Door AudioAsset v1: standalone PCM and mixer proof

**Scope:** actual isolated Linux C++ decoder and miniaudio no-device mixer only. The signed Project/Recipe loader, Rust/Jolt-authorized Door events, bundle staging, Vulkan smoke and editor authoring are **not accepted by this receipt**. No outside assets; fixture generates an original short nonmusic click. No hardware audio output was tested.

The initial isolated source patch `0b81c5ca6b0d1dee650202e572eafecaf777bb95693ed08608993469a2bdab5c` compiled successfully but failed the strict same custom open/close PCM equality assertion (exit 1). A separate diagnostic using the same source and comparison measured exactly two differing float samples out of 19,328 (the first stereo frame), 0 versus 0.0000610352; the rest were byte-exact. Both peaks were 0.125. The custom sound's pitch resampler retained one prior sample across the seek. The authored v1 PCM and the tested no-device engine both use 48 kHz; pitch is not changed and Doppler is disabled. The fix passes `MA_SOUND_FLAG_NO_PITCH` only when initializing the custom cue, eliminating unnecessary resampling in that same-rate configuration. The pinned miniaudio implementation may re-enable resampling when the physical device rate differs (miniaudio.h:77527); exact replay is proven only for this 48 kHz no-device test, not on hardware. It does not alter the legacy sound setup or any test assertion.

Actual tested source patch SHA256: `43d8c6578d940edf5ecd80344f03bac62821c8b1bc0dee10c9f1c713b9bc5383`. The standalone test was compiled with g++ (Debian 14.2.0-19) 14.2.0 against the existing pinned miniaudio build; the linked archive SHA256 was unchanged before and after. Build exit 0, test exit 0, no compiler diagnostic. The final integration patch changes only the explanatory source comment relative to that tested mixer source; its behavior and test assertions are unchanged. The table preserves the actual compiled source SHA.

Reproduce with the exact source and pinned dependency already built by native CMake, from repository root:

```sh
# MINIAUDIO_SOURCE and MINIAUDIO_ARCHIVE point to the CMake-pinned source
# directory and static library, respectively.
g++ -std=c++20 -O2 -DNDEBUG -Wall -Wextra -Wpedantic -pthread \
    -Inative/src -I"$MINIAUDIO_SOURCE" \
    native/tests/native_door_audio_test.cpp native/src/audio_engine.cpp \
    "$MINIAUDIO_ARCHIVE" -ldl -lm -o /tmp/native_door_audio_test
/tmp/native_door_audio_test
```

Actual coverage: bounded canonical PCM16 mono 48 kHz decode; six malformed/unsupported waveform negatives; explicit reviewed cue ownership and duplicate initialization rejection; exact legacy fallback stereo PCM equality across engines with and without another bound custom door; distinct custom PCM, nonzero peak; silent no-event/finite tail; exact open/close replay equality; restore stop with silence.

| Evidence | SHA256 |
|---|---|
| Decoder header | `60c5c54948a626817818de78a48b227589d7381714f0ce582422b14dd0696d70` |
| Mixer header | `85142b91aacb27f3dcf5d5050074cef3b5aaa2ca3166975f5825173a6d7981f9` |
| Mixer corrected source actually compiled | `f2e2ffb257fd82c64e74311cb6e4684a84f3ef157f74cac5edfb19bb74ede4d4` |
| Unchanged test source | `34c5b78a669f361e2d0060738772a5fb8883f671ba1f3b37bf17a9365941465b` |
| Pinned miniaudio archive | `de804847c8aa53743bdf15e1b456d835f3ca260b2e0db6e8a2d52e29a3281c15` |
| First linked executable (failed) | `4def5a1042474c246a9b3915628183e4ba8b60c7f24f046ccaef7e597801a529` |
| First failing stdout/stderr log | `b852da4c6626e4bba242bad13bf9366d9999b77592af5b497797326a8befeaca` |
| Measured failure diagnostic log | `907670fa6f1c26ded2c168ed41b2ee05a2bf505696ad5a2ad2a69a634bf65ce5` |
| Corrected executable | `4d16d5facb762b8a13996978fb2572e7d6cd53408c287e9ffcf7e5474bb7bd24` |
| Corrected build log (empty) | `e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855` |
| Corrected passing test log | `55706fec33ce3932dcd05e320c637f019932ac5615539b6d637ed747d7ad873a` |

The next coherent integrated source build must compile current `NativeProject` consumers together (the new trailing `ProjectBrick::door_audio` field changes ABI). Run `fate_native_door_audio`, `fate_native_door_audio_asset`, `fate_native_vulkan_door_audio_asset`, and existing Trigger/Door, package, runtime and editor regressions. Do not link the changed project structure to older project archives; this isolated test links none of them.
