/* PBx type. Replace only authenticated PBx-owned ranges. No extra RAM. */
OUTPUT_ARCH(nds32)
ENTRY(y_home)
auto_wah_save = 0x171024;
gp50_feature_table = 0x1b5144;
gp50_features_ram_block = 0x1b509c;
gp50_preset_mark_modified = 0x1b1d2a;
gp50_preset_number = 0x1b1d20;
pbx_copy = 0x19f1a8;
pbx_crc = 0x19f1c4;
pbx_decode = 0x19f44a;
pbx_encode = 0x19f2be;
pbx_layout_save = 0x170ed4;
pbx_scenes_command = 0x1b0ad4;
pbx_scenes_ready = 0x1b069a;
pbx_scenes_save = 0x1b1324;
gp50_expression_get = 0x1b1d92;
pbx_seed = 0x1b0600;
pbx_bound = 0x1b027e;
pbx_read_param = 0x1b03f2;
gp50_pbx_patch_volume_get = 0x1b2798;
pbx_equal = 0x1b0392;
pbx_observe = 0x1b06c2;
pbxf_dirty = 0x1b28b8;
pbx_wire_draw = 0x1717e0;
wf_window = 0x17742;
y_clock_source = 0x470f4;
b_clock_set = 0x470fc;
z_live_bpm = 0x472fa;
z_preset_name = 0x472b8;
wf_enter = 0x5c0e2;
wf_leave = 0x5c102;
wf_modified = 0x43d52;
wf_original_handler = 0x236f6;
wf_original_leave = 0x176a6;
wf_store = 0x4468a;
wf_notify = 0x4305e;
wf_register = 0x177aa;
wf_transfer = 0x48722;
wf_digit = 0x237b4;
wf_character = 0x237f8;
wf_move = 0x239a0;
wf_erase = 0x23950;
wf_escape = 0x23876;
wf_home = 0x236e8;
wf_record = 0x200106ad;
wf_number = 0x20010650;
wf_name = 0x20004dbc;
wf_changed1 = 0x2001090a;
wf_changed2 = 0x2001091e;
wf_claim = 0x19dad2;
wf_release = 0x19db1c;
wf_above = 0x19dfd0;
wf_dirty = 0x19dbd0;
wf_crc32 = 0x19d9ba;
wf_font = 0x1a77d4;
gp50_block_enabled = 0x1b1a82;
gp50_block_model = 0x1b1a66;
gp50_millis = 0x1b1d34;
gp50_param_count = 0x1b1bc2;
gp50_param_name = 0x1b1cf4;
pbx_model = 0x19f21a;
pbx_scale = 0x19f232;
pbx_scenes_present = 0x1b07e6;
pbx_scenes_replaced = 0x1b0a7c;
pbx_token = 0x19f1f4;
pbxf_family = 0x1712d8;
pbxf_metrics = 0x1b2872;
pbxf_order_ok = 0x170154;
pbxf_read_home = 0x1b28c6;
pbxf_read_order = 0x19ed34;
pfw_take = 0x19e01e;
x_sdk = 0x19e5d2;
soft_narrow = 0x17257c;
soft_small = 0x1a51fc;
soft_upper = 0x1a63f0;
soft_lower = 0x1a6fe0;
SECTIONS {
    .saving 0x1718dc : {
        command.o(.text .text.*)
        store.o(.text .text.ready .text.valid_source .text.pre .text.post .text.field .text.w_apply)
        . = 0x17217e - 0x1718dc;
        store.o(.text.w_submit .text.w_done)
        dialog.o(.text .text.*)
        screen.o(.text.band)
        . = 0x172642 - 0x1718dc;
        screen.o(.text .text.*)
        __saving_code = .;
        command.o(.rodata .rodata.*)
        store.o(.rodata .rodata.*)
        dialog.o(.rodata .rodata.*)
        screen.o(.rodata .rodata.*)
        . = ALIGN(4);
    }
    .midi 0x19def0 : {
        midi.o(.text .text.*)
        __midi_code = .;
    }
    .routes 0x19e072 : {
        route.o(.text.pfw_route)
        route.o(.text.y_screen .text.present .text.take .text.dismiss)
        __routes_code = .;
    }
    .display 0x1a4c44 : {
        lcd.o(.text.pf_*)
        . = 0x1a5554 - 0x1a4c44;
        lcd.o(.text.pbxf_draw)
        . = 0x1a6bde - 0x1a4c44;
        lcd.o(.text.pbxf_assigned)
        __display_code = .;
        lcd.o(.rodata .rodata.*)
        . = ALIGN(4);
    }
    .control 0x1a7b14 : {
        control.o(.text.pn_* .text.back .text.pbxf_sync)
        . = 0x1a7da0 - 0x1a7b14;
        control.o(.clock_input)
        lcd.o(.clock_draw)
        . = 0x1a8158 - 0x1a7b14;
        control.o(.text.pbxf_message .text.pbxf_exit .text.pbxf_complete)
        store.o(.text.w_finish .text.z_guard)
        . = 0x1a83d8 - 0x1a7b14;
        route.o(.text.y_strip_owner)
        . = 0x1a8410 - 0x1a7b14;
        screen.o(.ui.say)
        migration.o(.text.same_field)
        . = 0x1a8622 - 0x1a7b14;
        control.o(.text.pbxf_slot_allowed .text.pbxf_input)
        control.o(.text.deletable*)
        . = 0x1a8876 - 0x1a7b14;
        route.o(.text .text.*)
        . = 0x1a8d3a - 0x1a7b14;
        migration.o(.text .text.*)
        __control_code = .;
        control.o(.rodata .rodata.*)
        route.o(.rodata .rodata.*)
        migration.o(.rodata.z_cache.str1.4)
        . = 0x1a915c - 0x1a7b14;
        lcd.o(.clock_strings)
        . = ALIGN(4);
    }
    .forbidden : {
        *(.clock_*)
        *(.data .data.* .sdata .sdata.* .bss .bss.* .sbss .sbss.* COMMON)
        *(.text .text.* .rodata .rodata.* .srodata .srodata.*)
    }
    ASSERT(SIZEOF(.forbidden)==0, "Unexpected section or extra RAM")
    ASSERT(ADDR(.saving)+SIZEOF(.saving)<=0x175d00, "Saving overflow")
    ASSERT(gp50_pbx_dispatch==0x19def0 && ADDR(.midi)+SIZEOF(.midi)<=0x19df7e, "CC104 overflow")
    ASSERT(ADDR(.routes)+SIZEOF(.routes)<=0x19e24e, "Route overflow")
    ASSERT(ADDR(.display)+SIZEOF(.display)<=0x1a77d4, "Display overflow")
    ASSERT(ADDR(.control)+SIZEOF(.control)<=0x1a9300, "Control overflow")
    ASSERT(y_strip_owner==0x1a83d8, "Y meter ABI")
    ASSERT(pbxf_message==0x1a8158 && pbxf_exit==0x1a8168 && pfw_route==0x19e072, "Callback address")
    ASSERT(pbxf_slot_allowed==0x1a8622 && pbxf_draw==0x1a5554 && pbxf_assigned==0x1a6bde, "Display address")
}
