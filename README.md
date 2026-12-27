# NoBTClassic

Receive-only **simultaneous 69-channel `80 MS/s` / 35-channel `40 MS/s` Bluetooth Classic (BR/EDR) wideband FHSS receiver** for bare ESP32-S3 (`esp_sdr_rx` 10-bit raw IQ, zero external SDR).

## Design & Footprint

- **ESP32-S3 ELF footprint (`build-w-suite`, `ESP-IDF v6.1.1`):** **`8,544 B` `.text+.rodata`, `0 B` `.bss`**, zero dynamic allocation (`malloc` = 0), NASA Power-of-Ten (`<= 60` lines/fn, `P10_FN_LEN_CHECK bad=0`).
- **Mixed-radix 2×-oversampled 4-tap WOLA polyphase DFT (`2.0 MS/s`, `1.0 MHz` spacing):** `M=80` (`5×16` FFT, `69` simultaneous channels at `80 MS/s`) and `M=40` (`5×8` FFT, `35` simultaneous channels at `40 MS/s`, `1,152 µs` continuous = `1.84` BT Classic `625 µs` slots).
- **Exact `BCH(64,30)` blind access-code verifier:** `g(D) = (1+D)*0x37CD0EB67 = 0x585713DA9`, `PN = 0x83848D96BBCC54FC`, GIAC `0x9E8B33` (`0x475C58CC73345E72` Part G), 0- and 1-bit error correction with Barker disambiguation for the shared bit-0/bit-63 syndrome.
- **54-bit `1/3`-FEC header verifier & `BR`/`EDR`/`ID` classifier:** exploits post-whitening repetition triplets (`>= 14/18`) plus payload envelope variance ratio.
- **GFSK modulation index gate (`h ∈ [0.24, 0.365]`):** rejects BLE (`h ≈ 0.50`) via exact `2×2` OLS `(CFO, dev)` fit over steady-plateau (`bit == prev_bit`) Preamble+SyncWord bits.
- **Privacy invariant:** raw LAP/UAP/NAP, SyncWords, and payload bytes are never stored, logged, or serialized; only salted FNV-1a 16-bit `piconet_hash16` IDs (`0x0001` GIAC, `0x0002` LIAC).

## Host Verification (`-std=c11 -O2 -Wall -Wextra -Werror -Wconversion -Wno-sign-conversion`)

- **Test 1 (`bch_and_giac_vector`):** `GIAC PartG=0x475c58cc73345e72`, `64/64` 1-bit fixed.
- **Test 2 (`mixed_radix_fft_accuracy`):** `M=40/80 max_err=8.79e-06`.
- **Test 3 (`wideband_80m_69ch`):** `ac=5/5 giac=1 liac=1 id=2 br=2 edr=1 (BLE h=0.50 rej)`.
- **Test 4 (`fhss_40m_625us_hop_pair`):** `ch11->ch39 dt=625.0us hash=0x1093`.
- **Test 5 (`cfo_and_1bit_err_fec`):** `bit63 fixed, fec=18/18 cfo=65158Hz`.
- **Test 6 (`fault_injections`):** `6/6` rejected (`0` false triggers).

## Live Bare ESP32-S3 Hardware Results

Integrated in [`P1R4N351/Piranesi-SDR-Suite v10.0.0`](https://github.com/P1R4N351/Piranesi-SDR-Suite/releases/tag/v10.0.0) (strictly receive-only, `no_tx.cmake` PASS):

- **Combined live `80 MS/s` 69-ch spans:** **`222/222` (`118/118` SenseCAP Watcher `seq=39` + `104/104` M5StickS3 = `100.0%`, zero panics)**.
- **SenseCAP Watcher `seq=39` (6th-floor indoor workshop, `75.120 s`, `g=44`, `3,703 B` strict RFC-8259 SD record, `sha256=7974906e113917fd653c51dd5102fd787edc9604b583c59f452fc9623ba20335`):**
  - `c80=118/118`, `c40=107`, **`ac=73` (`br=51, edr=5, id=17`)**, `giac=0, liac=0, hops=0, odd=5, even=14`.
  - **`3` distinct salted `piconet_hash16` piconets across `32` active channels:** `0x865b` (`ch 0,10,15,55,61,62,64,66,77,78`, EDR on `ch 55`, two-crystal master/slave split `+15.32..+17.92 ppm` vs `-9.73..-10.93 ppm` + `ID` bursts `-5.20..+0.48 ppm`), `0x0712` (`ch 2,69,78`, `fec=18/18`, `+1.58..+8.47 ppm`), `0x67e2` (`ch 70`, `fec=18/18`, `err=1`, `+5.13 ppm`).
  - **Live AFH Wi-Fi Ch 6 avoidance hole:** **`ch 23..53 = 0/73` BCH(64,30) hits** directly across the `-37.9 dBFS` Wi-Fi Ch 6 spectral hump (peak at `ch 34`, `2436 MHz`).
- **M5StickS3 (indoor bench, `g=52`, Bruce restored post-test):**
  - `c80=104/104`, `c40=90`, **`ac=12` (`br=10, edr=2`, `fec=18/18` on all `12`)**, `odd=0, even=44, hops=0`.
  - Single salted piconet `0xfaaf` across **`8` active channels (`20,58,62,63,64,66,70,72`)**, splitting into BR (`-0.99..-3.61 ppm`) and EDR (`ch 58 +11.86 ppm`, `ch 70 +12.66 ppm`).
  - Same `ch 23..53` avoidance hole (`0/12` hits, peak `-36.2 dBFS` at `ch 46`).

## Known Limitations & `v1.1` Notes

- Dual-phase (`ph=0/1`) hits on the same channel within `<= 2 µs` (seen on Watcher `ch 55,64,66,78` and M5StickS3 `ch 20,63,72`) are counted separately and should be deduplicated in `v1.1`.
- Coarse `ch_bursts` uses mean `|dphi - mean|` over 64 samples, so some BLE advertising bursts (e.g. `ch 24` = BLE Ch 38, `4` bursts Watcher / `13` M5StickS3) appear in `ch_bursts` while `BCH(64,30)` + `18/18` FEC rejects them cleanly.
- BR packets reporting `pv=0.2..1.0` likely reflect `POLL`/`NULL` end-of-frame ramp-down or elevated `hv` failing `pv > 2*hv`.
- Intra-capture `625 µs` hop-pairs were `0/0` on both live runs (expected for `1,152 µs` bursts with sparse single-piconet slot occupancy).

## Build & Test

```sh
make clean && make test
```

License: `AGPL-3.0-or-later`. Strictly receive-only.
