# PBx Guitar · three-language interface for the GP-50

This branch is an offline source candidate on PBx Z1.1.0B (`992735d11c8c9ae36d10bf01e4147ad88e7f8265`). The usual [B workflow](../README.md) still targets the unmodified B release. This folder has a separate, temporary build. It does not package an update.

## How to use the selector

From Home, press PARA, select **SETTINGS** and open **LANGUAGE**. Turn PARA to highlight English, Español or Português. The marker on the right identifies the active choice. Short PARA applies it and returns to Settings. EXIT cancels. Language switching never calls the clock setter, a preset command, a save service or a MIDI transmitter.

The choice survives screen and preset changes **for the current session**. English is the initial value and the fallback for any invalid code. The selector states this limit in the current language. The SDK clears the component arena at startup ([platform source](../../sdk/sdk/nds/components/platform/gp50_features.c#L58)). The [feature API](../../sdk/sdk/DEVELOPER_GUIDE.md#L116) provides per-preset records. There is no validated PBx global preference slot. A byte in a preset could make language depend on the selected song. The stock global record, clock source and MIDI settings already have their own owners. All stay untouched.

## Scope

- The PBx renderer localizes the scene selector, Settings, Resources, Clock Source, deletion question, notices, the scene step of SAVE, whole-destination warning and error/recovery messages.
- Home keeps the original scene tags, preset name, module abbreviations, Master, BPM, P-VOL, assigned controls, icons and colors. Physical labels such as PARA, SAVE and EXIT stay consistent with the pedal.
- The original Valeton editor, name/number dialog, GLOBAL, tuner, drum and looper still use their existing resources. The stock editor's ASCII status interface and its exceptional `CHECK` and `BAD DATA` tags are unchanged. No verified SDK service adds another stock language or safely replaces those resource tables.
- The selection lives at byte 159 of the existing 160-byte `gp50_pbx_ui`, after the three knob values. Compile-time assertions guard both offsets. There is no heap allocation, added framebuffer, scene format change, DSP change, global write or new gesture in the editor.

## Run locally

Use Python 3.11+, Git and a C11 compiler. For cross-checks supply the same NDS32 tools as B. The measured target used GCC 16.2.0 and the pinned linker flags. A target build must first reproduce the B section and frame checks. The commands below run from the checkout root.

```sh
python3 -IBS pbx/locale/check.py
python3 -IBS pbx/locale/check.py --nds "$NDS_PREFIX" --sanitize
python3 -IBS pbx/locale/check.py --screens "$HOME/pbx-language-proof"
```

The optional screen directory must be new and outside the checkout. It receives synthetic PNGs at 160 × 128 in `en`, `es` and `pt`. The sanitizer option requires an ASan/UBSan-capable host compiler. These checks need neither a firmware image nor a connected device.

`check.py` applies [native.patch](native.patch) to copies of five PBx files in a temporary directory. It stages the SDK through the existing pinned procedure, compiles the new renderer and button handlers, and checks [measurements.json](measurements.json). The original files, stock package and B pins stay intact. To return to B, use the original B checkout or its normal build entry point. This process has no persistent device changes to undo.

## Text and fonts

[The dictionary](strings.json) holds 54 labels in three languages. [pack.py](pack.py) checks widths, Unicode normalization and the supported alphabet. It rejects unrepresentable text before compiling. Of 162 entries, 145 are distinct. A shared suffix pool takes 1,666 bytes instead of 1,904 bytes of separate one-byte strings. Three 16-bit offsets per key take 324 bytes. Eight new 5 × 7 cells (`¿ Á Ã Ç Í Ó ê ñ`) take 72 bytes of read-only mask data. Each small glyph advances six pixels. The large type, technical labels and existing PBx masks retain the B pixels. Generated tables only exist in the temporary build.

## Measured target layout

These are uncompressed, linked byte ranges. The last address is exclusive. The holes belong to distinct addresses.

| Region | B bytes | Candidate bytes | Candidate span | Available after linking |
| --- | ---: | ---: | --- | ---: |
| SAVE UI and handlers | 4,876 | 4,712 | `1718dc–172b44` | shared with next row |
| Icons and text pool | 0 | 2,220 | `172b44–1733f0` | 10,512 to `175d00` |
| Display | 9,096 | 8,652 | `1a4c44–1a6e10` | 464 before lower mask, 62 after |
| Control | 5,832 | 5,632 | `1a7b14–1a9114` | 492 |
| Routes | 426 | 426 | `19e072–19e21c` | 50 to linker guard |
| MIDI | 116 | 116 | `19def0–19df64` | 26 |
| Display adapter | 252 | 252 | `1717e0–1718dc` | fixed |

The application tail extends by **2,056 bytes**, leaving 10,512 of B's 12,568. The display and control spans shrink by 444 and 200 bytes respectively. These are internal gaps elsewhere. B's nominal 2,056-byte display remainder includes the 1,974-byte mask at `1a6fe0–1a7796`. Usable B gaps there were only 20 and 62 bytes. The new script enforces the lower mask boundary and checks the other three reservations as well. Read-only tables reuse existing holes. No writable section was added. The previously qualified component arena still has four spare bytes. No compressed size is claimed.

## Verification and boundaries

The host checks cover 466 routed input events, all nine language pairs, live versus highlighted selection, EXIT, stale or busy input, clock isolation, navigation, deletion guard, preset transitions, scene and CC104 flows, rollback, EXP and 256 record bit flips. They compare 125 views per language and 125 invalid-locale cases across two clipping grids with guards. Against B, 116 of 119 common English views are pixel-identical. The three changes show the additional language row. Home is identical in every language.

The public target check compares 72 static function frames, all fixed callback addresses and section digests. Two internal calls relocate with their callees (`y_transfer → w_transfer` and `y_home → clock_commit`). There is no undefined symbol or new writable allocation. MIDI, routes and the adapter retain their B digests.

A separate private instruction-level replay used the authenticated B image in memory. It compared all 500 synthetic views with C output (6,500 transfers, 10,240,000 pixels). In a separate scanner/FIFO test, 12 selector and Settings frames matched. All five clock values survived language changes with no configuration writes. An explicit clock change still enabled K2. Tap and the existing MIDI tempo path also ran in the model. That replay requires the private reference and simulation tools and is outside the source-only command.

| Mapped component stack | B | Candidate |
| --- | ---: | ---: |
| Panel | 416 | 416 |
| LCD | 352 | 352 |
| MIDI | 424 | 424 |
| SAVE | 408 | 408 |
| Register | 16 | 16 |

The longest bounded path leaves 88 of 512 bytes. The instruction audit includes known calls and the existing clock notification route. OS internals, unmodeled indirect calls, interrupt stacks and physical high-water measurements remain outside this bound.

No localized update container was built or installed. Physical LCD appearance, timing, audio, boot, long-term operation and hardware acceptance remain untested. The [existing licensing terms](../README.md#licensing) apply. No Valeton image, extracted material, preset, artwork or precompiled object is included.
