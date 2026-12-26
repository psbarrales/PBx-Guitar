# PBx Guitar for Valeton GP-50

This tree contains the **PBx Base V5 release** and its **Z1.1.0B** build baseline for PBx Guitar, an unofficial modification for the GP-50 running the 1.1.0 firmware family. It is a fork of [Peppercorn](https://github.com/sfranjou/Peppercorn/tree/0c04c3022db8a2157018f8323309b58c40b2d6fd) by Sebastian Franjou. That precise commit is the parent of this port. The original tree, tools, installer and notices are retained. Peppercorn's hosted installer builds Peppercorn. It does not build PBx.

## Language variants (P1.1.0E, P1.1.0S and P1.1.0P)

The [DLY V5 guide](locale/dly/README.md) covers the new scene format, limitations and downgrade precautions. The B build below is the common, known physical baseline. For a fixed-language alternative, use the [language build and verification guide](locale/README.md). It explains how to compile English (`en`, P1.1.0E), Spanish (`es`, P1.1.0S), or Portuguese (`pt`, P1.1.0P) with the same source. No per-language branches or on-device selector are required. PBx's own menus are localized. Original Valeton menus are unchanged. All three P builds passed offline verification. See the [changelog](../CHANGELOG.md) for the scope of the H1 hardware test. Keep a pre-V3 preset backup for rollback.

## Operation and evidence

- Press PARA on Home. In the lowercase language builds the left knob applies BASE, SC1 or SC2 immediately. EXIT keeps that scene on Home. In the original B build the knob previews a scene until you enter the editor. EDIT CHAIN opens the original editor for that scene. A new slot starts as a working copy. Short PARA and hold-to-reorder belong to the editor. There is one AMP and one CAB. The port adds no DSP instances or parallel routes.
- Use SAVE for the stock name and preset number, then select the scene with PARA and press SAVE. EXIT cancels. WHOLE PRESET replaces the destination. Saving to **another preset number replaces that entire destination**, including its previous scene set. Back up both slots beforehand. A staging acknowledgement is not a physical readback.
- CC104 values 0, 1 and 2 recall BASE, SC1 and SC2 respectively. Recall targets existing scenes and does not save. The compatible changes include managed bypass states, supported parameters and patch volume. Master, global No CAB, expression assignments and the original MIDI input configuration remain stock. A live EXP value is protected. A transition that would toggle the EXP-controlled block is refused.
- A scene record has 176 bytes for the entire three-scene set, with at most 42 parameter bindings. Actual capacity depends on the encoded models, ranges and differences. Synchronized times, unsupported slots and incompatible model changes cannot be freely captured. SAVE may refuse a conflict or full record. This is not three copies of an arbitrary complete patch.
- For Home BPM, open SETTINGS → CLOCK SOURCE, select **0 INTERNAL** and press PARA. EXIT cancels. B preserves the previous choice on upgrade. Clock values 1–3 block unassigned K2 tempo edits, 0 and 4 allow them. Stomp assignments take priority. A GP-50 owner confirmed that B booted, retained 1, and Home BPM responded after selecting 0. Physical persistence after reboot, all clock transports, audio quality and exhaustive pedal regressions remain unverified.

## Verify without firmware or artwork

Use a clean checkout, Python 3.11+ (tested with 3.13), Git and a C11 compiler. Run from the repository root, keeping build directories and Python caches outside the source tree.

```sh
python3 -IBS pbx/test.py
# Optional cross-link check with the toolchain described in sdk/sdk/NDS_TOOLCHAIN.md
python3 -IBS pbx/test.py --nds "$NDS_PREFIX"
```

The first command verifies the pinned 649-file upstream SDK, the firmware sources, four font masks generated from PBx's own grid and the frozen public model dictionary. It builds the actual control, scene, MIDI and record code against synthetic services in a temporary directory. Tests cover K1/K2/K3, clock preview and cancellation, stale and refused writes, five parameter changes, two bypasses, patch volume, CC filtering, EXP, rollback, record round-trip, single-bit corruption and rejection of a wrong firmware file. They simulate the ABI, not flash storage or audio. The optional check compiles and links the NDS32 application and verifies six section digests and 68 static frame sizes. It does not require the private build inputs below.

## Full local verification for maintainers

The public source alone cannot produce the exact branded image. Two inputs are intentionally external.

| Local input | Expected SHA-256 |
| --- | --- |
| Authorized original Valeton GP-50 1.1.0 BIN, 1,425,393 bytes, or a ZIP containing that BIN | `0e14f2b0293be233db3da8dc3573bf9135dddc575992055570842433dadae836` |
| Original PBx artwork PNG, 1024 × 1536, privately held | `c1ca53dac604b7bad73dddddb6ceec0af812b221e0d1c718795885dcd3777c6e` |

An arbitrary logo cannot reproduce B. No PNG, rendered boot image, firmware, compressed firmware, binary delta, release payload, extracted font, private build cache, preset, personal test bank, screenshot, or device dump is included in the PBx changes. Source code for the two artwork conversions is in `tools/badge.c` and `tools/logo.c`. The original stock dispatch table, hook bytes and glyphs come only from the supplied BIN at build time.

macOS prerequisites for an exact build include Xcode with CoreGraphics, ImageIO, xcrun and Apple Clang 17, Python 3.13, Git, Bash, liblzo2 2.10, [NDS32 GCC 16.2.0 and binutils 2.47](../sdk/sdk/NDS_TOOLCHAIN.md) and Arm GNU Toolchain 14.2.Rel1 binutils. Use a clean, trusted toolchain. The ARM stage is sensitive to the Apple Clang build. The validated ARM inputs used Apple builds `1700.3.19.1` and `1700.6.3.2`. Build `1700.0.13.5` produced different G output. A matching version string alone does not establish equivalence.

Set the variables below to absolute paths. The NDS prefix contains `bin/nds32le-elf-*`. The Arm directory contains `arm-none-eabi-*`. LZO is the shared library file. The default command verifies in a temporary directory without exporting a BIN.

```sh
python3 -IBS pbx/build.py "$GP50_STOCK" \
  --logo "$PBX_LOGO" --nds "$NDS_PREFIX" --arm "$ARM_BIN" \
  --clang "$APPLE_CLANG" --lzo "$LZO_LIBRARY"
```

For private use only, `--output` accepts a new .bin path outside the repository. No command communicates with hardware. The final gate requires **1,515,642 bytes** and SHA-256 `a5ad01a81dc4eb9cfa8957931d07c2689849ca1f5f84ff93e3d0dda9bb6e2323`. Keep mismatches as failed builds. Never bypass the pins.

The maintainer verification on Apple Silicon used 15 previously compiled and input-checked ARM objects from a compatible Mac, relinked the ARM stage, and compiled the NDS32 code locally. It reproduced the reference image exactly. That private replay harness is excluded. A brand-new ARM compile on another machine with the public command is not independently certified.

## Source map and trust boundary

1. `tools/stage.py` verifies upstream before adapting a temporary SDK tree. `platform/sdk.patch` is a text diff against seven MIT source files. The staged manifest is checked against a separate fingerprint. The unmodified upstream `firmware/build_custom.sh` builds the pinned intermediate application with the PBx feature sources. Its historical UI scaffolding is required for layout. It is never offered as an output.
2. `features/` contains scene storage, controls and layout. `tools/catalog_v2.py` regenerates the dictionary from Peppercorn's public API catalogue. `platform/` provides the first-stage ABI. `native/` implements the final B application, display adapters, scene navigation, SAVE transactions, migration and clock control. `tools/link.py` pins placement and verifies static frame sizes.
3. `tools/compose.py` assembles the approved callbacks and restores stock GLOBAL and CC dispatch from local input. `tools/fonts.py` and `tools/stocktype.py` produce glyph coverage locally. The SDK verifies the header and every region CRC, region digests and final image SHA-256. The previous component stack analysis found 424 of 512 bytes on the largest reviewed path. It excludes stock internals and interrupt stacks. Hash equivalence is not a hardware safety guarantee.

## Recovery and maintenance

Preserve the original firmware, a known working firmware version, and verified independent backups of presets and global settings. Before any manual installation, check the model and power supply. Follow Valeton's official GP-50 and Suite instructions, including the documented Restore procedure if normal update mode fails. To revert, use a trusted compatible official image and restore your backups if necessary. Stock firmware may ignore or discard PBx scene data. Reverting Git changes has no effect on the pedal.

Future changes should start from the current source. Review any upstream update in isolation. Addresses, service contracts, toolchain output and memory limits are specific to this base. Changing a digest is not a compatibility test.

## Licensing

See [LICENSE](../LICENSE) and [LICENSING.md](../LICENSING.md). PBx source contributions in this directory use the project's MIT terms. Retain the original notices, including [Peppercorn's third-party notices](../site/THIRD_PARTY.md) and [SDK credits](../sdk/sdk/FEATURE_THIRD_PARTY.md). Peppercorn's existing installer and miniLZO combination remains [GPL-2.0](../site/installer/LICENSE.md). The new local build uses an externally supplied LZO library. No rights to Valeton firmware, its derived material, trademarks or the separate PBx artwork are granted here. Use only authorized local inputs. Do not redistribute the generated firmware.
