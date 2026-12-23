/* Written by tools/gen_asset_names.py from tools/asset_names.py
 * (build 187): edit that, then run this. The C extractors' names
 * for the assets whose ROM label or file says nothing, in the
 * Python's order. */

#include "asset_names.h"

#include <stddef.h>

/* PalettePtrs by index; NULL where there is no name. */
const char *const EX_PALETTE_NAMES[77] = {
    "sega_logo",
    "title_screen",
    "field_common",
    "level_motavia_outside",
    "level_dezolis_skure",
    "level_motavia_towns",
    "level_uzo",
    "level_underwater_passage",
    "unused_08",
    "level_tubes",
    "level_blue_dam",
    "level_yellow_dam",
    "level_green_dam",
    "level_red_dam",
    "level_shure_nido",
    "level_climatrol",
    "level_roron",
    "portrait_rolf",
    "portrait_nei",
    "portrait_rudo",
    "portrait_amy",
    "portrait_hugh",
    "portrait_anna",
    "portrait_kain",
    "portrait_shir",
    "portrait_librarian",
    "portrait_data_memory_clerk",
    "portrait_doctor",
    "portrait_clone_lab_grandma",
    "portrait_item_seller",
    "portrait_weapon_seller",
    "portrait_armor_seller",
    "portrait_ustvestia",
    "portrait_dezolian_1",
    "portrait_dezolian_2",
    "portrait_dezolian_3",
    "portrait_dezolian_4",
    "portrait_item_keeper",
    "portrait_central_tower_outside",
    "portrait_central_tower_outside_copy",
    "portrait_governor",
    "portrait_roof_spaceship",
    "portrait_central_tower_outside_2",
    "portrait_library_graph",
    "portrait_radar",
    "portrait_radar_copy_1",
    "portrait_radar_copy_2",
    "battle",
    "dream",
    "portrait_teleport_clerk",
    "library_graph_overlay",
    "level_biosystems_lab",
    "level_control_tower",
    "nei_death_picture",
    "nei_body_picture",
    "level_crevice",
    "level_gaira",
    "flight_from_dezolis",
    "flight_from_motavia",
    "portrait_lutz",
    "flight_spaceship",
    "level_esper_mansion",
    "level_noah",
    "level_naval",
    "level_menobe",
    "level_ikuto",
    "level_guaron",
    "unused_43",
    "ending_page_1",
    "ending_page_2",
    "ending_page_3",
    "ending_page_4",
    "ending_page_5",
    "ending_page_6",
    "ending_wipe",
    "ending_last_picture",
    "level_dezolis_towns",
};
const int EX_PALETTE_NAME_COUNT = 77;

/* The level tilesets by index, in the Python's order. */
const ExIndexName EX_TILESET_NAMES[] = {
    { 0, "motavia_outside" },
    { 1, "dezolis_skure" },
    { 2, "towns" },
    { 3, "caves" },
    { 5, "motavia_dungeons" },
    { 6, "dezolis_dungeons" },
    { -1, NULL }
};

const ExNamePair EX_SPRITE_ART_NAMES[] = {
    { "loc_5814A", "motavian_young_man" },
    { "loc_58646", "motavian_young_woman" },
    { "loc_58A5C", "motavian_old_man" },
    { "loc_58E04", "motavian_child" },
    { "loc_59272", "dezolian" },
    { "loc_59A10", "roron_mota" },
    { "loc_59FB6", "musk_cat" },
    { "loc_5A410", "darum" },
    { "loc_5A886", "teim" },
    { "loc_5AE9C", "explosions" },
    { "loc_5B452", "dead_body" },
    { "loc_5B5B4", "esper" },
    { "loc_5BCA2", "esper_mansion_b1_pieces" },
    { "loc_5C366", "esper_mansion_b1_mover" },
    { "loc_5C67E", "esper_mansion_door" },
    { "loc_5C900", "mother_brain_image" },
    { "loc_5D05E", "neifirst" },
    { "loc_5D12C", "gaira_ring" },
    { "loc_5D1A8", "dungeon_door" },
    { "loc_5D560", "dezolis_chest" },
    { "loc_5D710", "motavia_chest" },
    { "loc_5D98E", "jet_scooter" },
    { "loc_5DFEA", "earthman_leader" },
    { "loc_5E322", "pump" },
    { NULL, NULL }
};

const ExNamePair EX_LEVEL_ANIM_NAMES[] = {
    { "loc_760D8", "motavia_outside" },
    { "loc_762D8", "underwater_passage" },
    { NULL, NULL }
};

const ExNamePair EX_ART_RENAMES[] = {
    { "cen_tow_out_port", "central_tower_outside_portrait" },
    { "cen_tow_roof_port", "roof_spaceship_portrait" },
    { "cl_grandma_port", "clone_lab_grandma_portrait" },
    { "item_keeper_port", "item_keeper_portrait" },
    { "mot_arm_sel_port", "armor_seller_portrait" },
    { "mot_doctor_port", "doctor_portrait" },
    { "mot_item_sel_port", "item_seller_portrait" },
    { "mot_save_empl_port", "data_memory_clerk_portrait" },
    { "mot_tele_empl", "teleport_clerk_portrait" },
    { "mot_wpn_sel_port", "weapon_seller_portrait" },
    { "tit_scr_copyright_art", "title_copyright_art" },
    { "tit_scr_phan_star_logo_art", "title_logo_art" },
    { "title_scr_bg_art", "title_background_art" },
    { "title_scr_women_art", "title_figures_art" },
    { "battle_carrier_act", "battle_carrier_art" },
    { NULL, NULL }
};

const char *const EX_ART_NOT_ART[] = {
    "lutz_port_tile_ind",
    "tit_scr_background_tile_ind",
    "tit_scr_bg_tile_ind",
    "tyler_port_tile_ind",
    "tylr_spc_monitor_tile_ind",
    NULL
};

const ExRamp EX_RAMPS[] = {
    { "CyclingPal_SegaLogo", "sega_logo_sweep", 31 },
    { "loc_6B10", "ending_credits_fade", 4 },
    { NULL, NULL, 0 }
};

const ExNamePair EX_DRUM_SAMPLE_FILES[] = {
    { "zloc_118", "kick" },
    { "zloc_299", "snare" },
    { "zloc_A99", "tom" },
    { "zloc_129A", "open_hat" },
    { "zloc_189B", "closed_hat" },
    { "zloc_1A9C", "unused" },
    { NULL, NULL }
};

const ExNamePair EX_MUSIC_FILES[] = {
    { "FMFreqs", "note_frequencies.json" },
    { "FMInsPtrs", "fm_instruments.json" },
    { NULL, NULL }
};

const ExNamePair EX_TABLE_FILES[] = {
    { "FadeEffectArray", "dissolve_order.json" },
    { NULL, NULL }
};

const ExNamePair EX_SCRIPT_FILES[] = {
    { "EndingCredits_Script", "ending_credits.txt" },
    { NULL, NULL }
};

const char *const EX_INSTRUMENT_NAMES[] = {
    "selection",
    "level_up",
    "item_received",
    "explosion",
    "level_changed",
    "fell_in_hole",
    "revived",
    "poison_cured",
    "alarm",
    "hidapipe",
    "teleport",
    "door_open",
    "dam_opened",
    "jet_scooter",
    "spaceship_departed",
    "spaceship_landed",
    "dangerous_floor",
    "musik",
    "boomerang",
    "sword",
    "claw",
    "slasher",
    "shotgun",
    "strong_gun",
    "effect_b8",
    "effect_b9",
    "damage_red_screen",
    "foi",
    "zan",
    "vol",
    "tsu",
    "shinb",
    "eijia",
    "gaj",
    "deban",
    "healed",
    "effect_c4",
    "neifirst_attack",
    "whip",
    "whistle_attack",
    "polezi_attack",
    "pulser_attack",
    "terakite_attack",
    "fire_ant_attack",
    "bee_attack",
    "amoeba_attack",
    "blaster_attack",
    "van_attack",
    "van_attack_2",
    "spinner_attack",
    "mosquito_attack",
    "locust_attack",
    "unused_52",
    "enemy_killed",
    "pause",
    "unused_55",
    "unused_56",
    "unused_57",
    "unused_58",
    "unused_59",
    "unused_60",
    "unused_61",
    "unused_62",
    "unused_63",
    "bass",
    "phantasy_mid",
    "phantasy_chords",
    "movement_chords",
    "phantasy_mid_2",
    "my_home_mid",
    "phantasy_high",
    "phantasy_chords_2",
    "restoration_high",
    "silent_zone_low",
    "step_up_chords",
    "silent_zone_chords",
    "pleasure_high",
    "pleasure_high_2",
    "pleasure_chords",
    "pleasure_chords_2",
    "pleasure_chords_3",
    "pleasure_high_3",
    "exciting_town_mid",
    "exciting_town_high",
    "exciting_town_chords",
    "secret_ways_mid",
    "secret_ways_chords",
    "advanced_high",
    "advanced_high_2",
    "mystery_high",
    "mystery_high_2",
    "mystery_bass",
    "mystery_chords",
    "violation_mid",
    "violation_high",
    "violation_low",
    "under_mid",
    "under_mid_2",
    "under_chords",
    "bracky_news_chords",
    "bracky_news_mid",
    "bracky_news_mid_2",
    "unused_102",
    "power_chords",
    "rise_or_fall_chords",
    NULL
};

const char *const EX_ENVELOPE_NAMES[] = {
    "vibrato",
    "power_vibrato",
    "scoop",
    "short_scoop",
    NULL
};
