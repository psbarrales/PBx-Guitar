# PBx Guitar changelog

## PBx Base · GP-50 1.1.0 · Base-V5

This release uses **P1.1.0E** (English), **P1.1.0S** (Spanish) and **P1.1.0P** (Portuguese). Older builds used the same display labels. Use the [full SHA-256 table](pbx/locale/README.md) and the `Base-V5` filename to identify this release.

### Changes since the DLY V3 source release

- Hold B from Home to cycle Preset Nav, Stomp and Scene Nav. Both switches light yellow in Scene Nav. A and B step through existing scenes, skipping empty slots. Scene Nav resets on power-off.
- Home hides bypassed effects unless assigned to Stomp 1 or 2. The chain view updates from the live enable state, including MIDI changes. Edit Chain retains all modules and their original order.
- Compatible delays can store their model, free time or rhythmic division, Sync and Trail independently. Slapback supports Trail and 20–300 ms, with no Sync control. Saving Slapback in BASE and Tape in SC1 no longer fails the original-model check.
- Confirmed SAVE refusals can reload the source automatically. This may discard unsaved edits. An uncertain write still requires verification. Existing DLY parameter ownership and storage checks remain in force.

### Compatibility and evidence

**Back up presets before writing.** V1–V4 remain readable. An independent DLY record containing Slapback uses V5. U1 cannot edit V5. Use an appropriate pre-change backup for a downgrade. Reusing the P display prefix does not confer compatibility with older P builds.

The owner confirmed on a GP-50 running H1 that different delay types could be saved in different scenes of one preset. The P images were rebuilt offline. Across all five decompressed regions the only difference from the corresponding H1 image was the version prefix at `0x140f34`. Container checksums were regenerated. This does not establish physical acceptance of P by the updater, exhaustive model compatibility or uninterrupted audio tails.

[Build and use in English, español and português](GUIDE.md) · [DLY format and rollback](pbx/locale/dly/README.md)
