# PBx Guitar · fixed-language GP-50 builds

All three languages share one source tree on `main`. Choose one language at build time. Each file keeps that language through reboots and preset changes. There is no language page, runtime translation table or saved language preference. Changing the language requires a different image.

| Build switch | Device version | PBx text | HTFW bytes |
| --- | --- | --- | ---: |
| `--language en` | P1.1.0E | English | 1,515,638 |
| `--language es` | P1.1.0S | Español | 1,515,632 |
| `--language pt` | P1.1.0P | Português | 1,515,623 |

The version field at `0x140f34` holds eight bytes, including the NUL. The [pinned version validator](../../sdk/scripts/ui_theme.py#L139) allows a single suffix, so the filename carries the two-letter language code. The prefix P identifies PBx. The suffix E, S or P identifies English, Spanish or Portuguese. These builds are equivalent alternatives based on B.

## Scope

Home → PARA opens the PBx menu. K1 previews BASE / SC1 / SC2. EDIT CHAIN opens the original editor for the selection. SETTINGS contains Resources, Clock Source and, when permitted, deletion of a secondary scene. EXIT returns without applying a clock preview. The original name and number dialog precedes the localized scene step. Only SAVE commits the choice.

The generator substitutes 49 entries in private copies of the PBx LCD and SAVE renderers. Technical labels, preset names, model names and original Valeton menus retain B's behavior. The GP-50 editor, GLOBAL, tuner, drum, looper, startup artwork, DSP, scene records, MIDI mappings, clock service, EXP and storage logic stay on B. Stock text can still appear in English. This branch supersedes the session selector experiment at `8f34634dd48e1323439dc85d4d71d5dd2f44f368`. The [B build](../README.md) remains available unchanged.

## Check without a firmware file

Run from the repository root with Python 3.11 or later, Git and a C11 compiler. The host tests need no vendor firmware or private artwork. Use the NDS32 toolchain described in the [B instructions](../README.md) to check the link. Omit `--sanitize` if the host compiler has no ASan or UBSan.

```sh
python3 -IBS pbx/locale/check.py --language es --sanitize
for lang in en es pt
do
  python3 -IBS pbx/locale/check.py --language "$lang" --nds "$NDS_PREFIX" --sanitize || exit 1
done
```

Add `--screens /new/private/directory` to one command to export its 160 × 128 PNGs. Each palette has its own directory. The tests cover 125 states across four palettes, two clipping grids with guard words, 643 navigation events, clock previews, cancellation, CC104, scene and EXP regressions and the original B Home. English matches all 500 B reference frames. [Measurements](measurements.json) pin the host frame streams, cross-linked sections and private container identities.

## Compose a private image

Use an authorized GP-50 1.1.0 input and the exact retained or locally built [B](../README.md#full-local-verification-for-maintainers). B's SHA-256 is `a5ad01a81dc4eb9cfa8957931d07c2689849ca1f5f84ff93e3d0dda9bb6e2323`. Building B from scratch also requires the private original artwork. The assembler accepts only B with that digest. It does not fetch inputs. Keep all firmware, artwork and generated files outside this checkout.

From the repository root, set `STOCK` to the authorized original BIN, `PBX_B` to the verified B image, `NDS_PREFIX` to the NDS32 toolchain prefix, `LZO_LIBRARY` to the liblzo2 shared library and `PRIVATE` to an existing private output directory outside the checkout. Use absolute paths. Run only the command for the desired language, or run all three to produce three independent images:

```sh
# English · P1.1.0E
python3 -IBS pbx/locale/build.py "$STOCK" --base-b "$PBX_B" \
  --language en --nds "$NDS_PREFIX" --lzo "$LZO_LIBRARY" \
  --output "$PRIVATE/PBx-Guitar-GP50-P1.1.0E-EN.bin"

# Español · P1.1.0S
python3 -IBS pbx/locale/build.py "$STOCK" --base-b "$PBX_B" \
  --language es --nds "$NDS_PREFIX" --lzo "$LZO_LIBRARY" \
  --output "$PRIVATE/PBx-Guitar-GP50-P1.1.0S-ES.bin"

# Português · P1.1.0P
python3 -IBS pbx/locale/build.py "$STOCK" --base-b "$PBX_B" \
  --language pt --nds "$NDS_PREFIX" --lzo "$LZO_LIBRARY" \
  --output "$PRIVATE/PBx-Guitar-GP50-P1.1.0P-PT.bin"
```

Omit `--output` to validate in memory. Output must be a new file. The command runs the host checks, links B and the requested variant, checks addresses, static frames and read-only sections, then verifies input identity, the stock and B round trips, header and region CRCs, region destinations and sizes, permitted byte spans, candidate readback and inverse reconstruction of B. C/G/F must match B exactly. English differs from B only at the prefix and suffix bytes of the version field. Each new variant differs from its preceding same-language image only at `0x140f34` and `0x140f3a` after decoding. Compression can change the file length. No device or network service is needed.

| Device version | Header CRC16 | SHA-256 of the private BIN |
| --- | --- | --- |
| P1.1.0E | `4aa3` | `78f33f91e255f2411a3838cb7f6601d599139c28944d4cb2626be17ce7e3844d` |
| P1.1.0S | `c380` | `b00cd8cd2deb859b5c244643be9e756a598dd07acb55f17ca454d291b5246eeb` |
| P1.1.0P | `8254` | `f2de84d8f4c652c37ed5e9086c440747f5030bb1749f78de9738bb825ba5603b` |

## Bounds and recovery

| Section | EN used / free | ES used / free | PT used / free |
| --- | ---: | ---: | ---: |
| Display up to the lower mask | 9,096 / 20 | 8,980 / 136 | 8,960 / 156 |
| Control | 5,832 / 292 | 5,840 / 284 | 5,840 / 284 |
| Saving | 4,876 / 12,568 | 4,916 / 12,528 | 4,916 / 12,528 |

All entries are bytes. The lower mask occupies 1,974 bytes from `0x1a6fe0`, followed by a separate 62-byte gap. The display figures use the first contiguous boundary. ES and PT place read-only strings and 36 or 45 bytes of additional accents in a verified internal display gap. The linker keeps all four original mask holes clear. The executable adds no writable section. The UI stays at 160 bytes with all 68 static frame sizes preserved.

The separate private instruction tests exercised the packed callbacks, boot adapters and LCD against the host, using synthetic drivers and RAM-backed storage. The largest modeled call path is 424/512 bytes, excluding interrupts and unmodeled operating-system and indirect calls. The public check command alone verifies static frames and pinned code identities. Hardware timing, audio, physical persistence and updater acceptance remain unverified for P1.1.0E, P1.1.0S and P1.1.0P.

Keep a separate verified B file, official stock file and preset backup for recovery. The inverse test reconstructs B in memory. Physical recovery requires an independently authorized installation and is outside these scripts. Do not distribute vendor firmware or derived containers. See [Peppercorn licensing](../../LICENSING.md).
