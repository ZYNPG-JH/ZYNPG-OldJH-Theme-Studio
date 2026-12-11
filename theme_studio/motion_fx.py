#!/usr/bin/env python3
"""
Motion-FX v2 Reactive Driving-State Engine for all 90 Bespoke Free-Canvas Themes
(`story_20` + `legacy_20` + `cinema_50`).

Evaluated identically by both `ztheme-studio.exe` (`ztheme-render/src/layouts.rs`)
and AE5i firmware (`minidash/src/theme_renderer.cpp`).

6 Story-Matched Kinetic Systems (`fx_style`):
  - `blades`   : Lateral racing light blades + mid-speed inner edge rush + peak-RPM shift strip
  - `reticle`  : Tactical cockpit corner brackets + speed lock ticks + RPM shift bar + core surge
  - `aura`     : Elliptical radiant power blooms + awakened core bloom (`speed_kmh>=55`) + RPM strip
  - `horology` : Fine metallic chronometer top/bottom hairlines + 2-stage RPM shift strip + warm sheen
  - `poetic`   : Diffused misty corner blooms + subtle water-reflection horizon shimmer
  - `daylight` : Crisp solid architectural edge rules & top RPM shift stripe (`is_light=True`, zero dark mud)

Dynamic Upgrades Applied Automatically to Every Theme:
  1. 3-tier speed warning escalation (`warn_val=80`, `red_val=98`)
  2. Bi-directional horizontal `power_w` torque/KERS bars (`min_val=-2000`, green negative fill `border_color`)
  3. High-RPM shift indicator (`motor_rpm>=900`), Overdrive (`power_w>=2800`), Regen (`power_w<-50`),
     Parked (`gear==0`, opaque scrim), Charging (`lamp_charging`, opaque top priority)
  4. Smart auto-hiding top telltales (`LEFT`, `BEAM`, `CRUISE`, `CHARGE`, `LOW BAT`, `STAND`, `RIGHT`)
  5. Personalized `boot_anim` title & palette sync
"""

from __future__ import annotations

import sys
from pathlib import Path
from typing import Any

NB3_DIR = Path(__file__).resolve().parent / "nb3_originals"
if str(NB3_DIR) not in sys.path:
    sys.path.insert(0, str(NB3_DIR))

from nb3_studio import el  # noqa: E402

MAX_CANVAS_ELEMENTS = 48


def _p(
    sport_tag: str,
    badge_pos: tuple[int, int, int],
    sport_rgb: str,
    boost_rgb: str,
    warn_spd_hex: str,
    *,
    fx_style: str = "blades",
    aura_pos: tuple[int, int, int, int] | None = None,
    telltale_l_x: int = 14,
    beam_x: int = 90,
    cruise_x: int | None = None,
    chg_x: int = 258,
) -> dict[str, Any]:
    if cruise_x is None:
        cruise_x = 170 if telltale_l_x < 100 else (chg_x + 92)
    return {
        "sport_tag": sport_tag,
        "badge_pos": badge_pos,
        "sport_rgb": sport_rgb,     # 6-hex RGB without alpha
        "boost_rgb": boost_rgb,     # 6-hex RGB without alpha
        "warn_spd_hex": warn_spd_hex,
        "fx_style": fx_style,
        "aura_pos": aura_pos,
        "telltale_l_x": telltale_l_x,
        "beam_x": beam_x,
        "cruise_x": cruise_x,
        "chg_x": chg_x,
    }


MOTION_PROFILES: dict[str, dict[str, Any]] = {
    # ------------------------------------------------------------------ story_20
    "st_01_wandering_earth": _p("MOSS OVERDRIVE",   (162, 66, 186), "00D4FF", "FACC15", "#FFFACC15", fx_style="reticle", telltale_l_x=162, beam_x=240, cruise_x=554, chg_x=642),
    "st_02_mingyuexiang":    _p("MOONLIGHT RUSH",   (184, 82, 174), "EAB308", "6EE7B7", "#FFF59E0B", fx_style="poetic"),
    "st_03_asuka_unit02":    _p("EVA-02 BEAST",     (464, 10, 196), "FF2A3C", "FFB800", "#FFFFB800", fx_style="blades"),
    "st_04_matrix_rain":     _p("BULLET TIME",      (464, 10, 196), "00FF41", "A3E635", "#FFA3E635", fx_style="reticle"),
    "st_05_akira_kaneda":    _p("KANEDA OVERDRIVE", (392, 232, 240), "FF1E42", "00E5FF", "#FFFFD000", fx_style="blades"),
    "st_06_cyber_edgerunner": _p("SANDEVISTAN MAX", (520, 8, 210),  "FACC15", "00F0FF", "#FFFF2A85", fx_style="blades"),
    "st_07_initial_d_ae86":  _p("TOUGE REDLINE",    (402, 84, 220), "FF8800", "EF4444", "#FFFF8800", fx_style="horology"),
    "st_08_dune_arrakis":    _p("SHAI-HULUD SURGE", (402, 246, 220), "F59E0B", "38BDF8", "#FFEA580C", fx_style="aura", aura_pos=(312, 210, 400, 130)),
    "st_09_tron_legacy":     _p("GRID LIGHTSPEED",  (402, 232, 220), "00F0FF", "FF6B00", "#FFFF6B00", fx_style="blades"),
    "st_10_dunhuang_gilt":   _p("FEITIAN BOOST",    (540, 12, 210), "F59E0B", "10B981", "#FFF59E0B", fx_style="poetic"),
    "st_11_f1_cockpit_pov":  _p("DRS ACTIVE",       (402, 474, 220), "22C55E", "A855F7", "#FFA855F7", fx_style="blades"),
    "st_12_porsche_tri_dial": _p("SPORT PLUS",      (402, 32, 220), "EAB308", "EF4444", "#FFF59E0B", fx_style="horology"),
    "st_13_vision_spatial":  _p("SPATIAL BOOST",    (402, 530, 220), "38BDF8", "A855F7", "#FF38BDF8", fx_style="reticle"),
    "st_14_fighter_hud":     _p("AFTERBURNER",      (402, 492, 220), "34EE8E", "FBBF24", "#FFFBBF24", fx_style="reticle"),
    "st_15_kyoto_samurai":   _p("CRIMSON SLASH",    (72, 412, 200), "E11D48", "F59E0B", "#FFF59E0B", fx_style="poetic"),
    "st_16_steampunk_airship": _p("FULL STEAM",     (412, 12, 200), "F59E0B", "FBBF24", "#FFF59E0B", fx_style="horology"),
    "st_17_synthwave_miami": _p("TURBO 1984",       (412, 12, 200), "FF2E93", "00F0FF", "#FFFF2E93", fx_style="blades"),
    "st_18_deep_sea_titan":  _p("ABYSSAL SURGE",    (402, 24, 220), "06B6D4", "818CF8", "#FF22D3EE", fx_style="poetic"),
    "st_19_pixel_arcade":    _p("8-BIT NITRO",      (402, 158, 220), "22D3EE", "FACC15", "#FFFACC15", fx_style="blades", telltale_l_x=222, beam_x=298, cruise_x=554, chg_x=644),
    "st_20_bauhaus_daylight": _p("SPORT // 020",    (450, 12, 210), "DC2626", "EA580C", "#FFEA580C", fx_style="daylight"),
    # ------------------------------------------------------------------ legacy_20
    "lg_01_eva_nerv":        _p("UNIT-01 BERSERK",  (484, 28, 210), "4ADE80", "A855F7", "#FFF59E0B", fx_style="reticle"),
    "lg_02_cyber_kitsune":   _p("KITSUNE RUSH",     (70, 430, 210), "E11D48", "F59E0B", "#FFF59E0B", fx_style="aura", aura_pos=(560, 120, 380, 300)),
    "lg_03_kitsune_mask":    _p("BLOSSOM BOOST",    (520, 8, 210),  "FB7185", "F59E0B", "#FFF59E0B", fx_style="aura", aura_pos=(90, 120, 360, 320)),
    "lg_04_persona_joker":   _p("SHOWTIME MAX",     (512, 504, 226), "DC2626", "F59E0B", "#FFFACC15", fx_style="blades"),
    "lg_05_persona_phantom": _p("PHANTOM BOOST",    (44, 526, 216), "E11D48", "F59E0B", "#FFFACC15", fx_style="blades"),
    "lg_06_sakura_shrine":   _p("SAKURA WIND",      (48, 464, 210), "F472B6", "38BDF8", "#FFFBBF24", fx_style="poetic"),
    "lg_07_gundam_ntd":      _p("NT-D DESTROY",     (402, 546, 220), "EF4444", "38BDF8", "#FFF59E0B", fx_style="blades"),
    "lg_08_eva_entry_plug":  _p("LCL OVERCLOCK",    (402, 540, 220), "4ADE80", "FB923C", "#FFFB923C", fx_style="reticle"),
    "lg_09_ktm_superduke":   _p("RACE ATTACK",      (46, 520, 220), "FF6B00", "FACC15", "#FFFF6B00", fx_style="blades"),
    "lg_10_ducati_corsa":    _p("CORSA RACE",       (402, 8, 220),  "E11D48", "F59E0B", "#FFFACC15", fx_style="blades"),
    "lg_11_revuelto_hex":    _p("CORSA V12",        (402, 8, 220),  "FF5722", "FF8A00", "#FFFF8A00", fx_style="blades"),
    "lg_12_su7_hypermi":     _p("HYPERMI BOOST",    (52, 416, 220), "38BDF8", "34EE8E", "#FF38BDF8", fx_style="blades"),
    "lg_13_hyper_plasma_gt": _p("PLASMA OVERDRIVE", (402, 506, 220), "F97316", "EF4444", "#FFF59E0B", fx_style="blades"),
    "lg_14_bauhaus_titanium": _p("CHRONO SPORT",    (56, 514, 220), "EA580C", "DC2626", "#FFEA580C", fx_style="horology"),
    "lg_15_orbital_horizon": _p("ORBITAL BURN",     (402, 434, 220), "38BDF8", "22D3EE", "#FF38BDF8", fx_style="reticle"),
    "lg_16_quantum_orb":     _p("QUANTUM WARP",     (402, 502, 220), "38BDF8", "818CF8", "#FFF59E0B", fx_style="reticle"),
    "lg_17_neural_synapse":  _p("NEURAL OVERCLOCK", (402, 566, 220), "10B981", "22D3EE", "#FFF59E0B", fx_style="reticle"),
    "lg_18_xuanwu_mech":     _p("XUANWU AWAKEN",    (676, 424, 220), "10B981", "D4AF37", "#FFD4AF37", fx_style="aura", aura_pos=(330, 150, 360, 260)),
    "lg_19_liquid_chrome":   _p("PRISM HYPER",      (402, 508, 220), "A855F7", "38BDF8", "#FFA855F7", fx_style="blades"),
    "lg_20_prism_fluid":     _p("FLUID BOOST",      (628, 544, 220), "22D3EE", "A855F7", "#FF22D3EE", fx_style="blades"),
    # ------------------------------------------------------------------ cinema_50 (Anime cn_01..25)
    "cn_01_spirited_away":   _p("SEA TRAIN OVERDRIVE", (44, 34, 218),  "EF4444", "F59E0B", "#FFF59E0B", fx_style="poetic"),
    "cn_02_totoro_forest":   _p("FOREST SPIRIT RUSH",  (44, 34, 214),  "34D399", "FDE68A", "#FFFDE68A", fx_style="poetic"),
    "cn_03_howls_castle":    _p("CALCIFER BURN",       (540, 26, 206), "F59E0B", "EF4444", "#FFF59E0B", fx_style="horology"),
    "cn_04_your_name":       _p("TWILIGHT COMET",      (44, 34, 208),  "F472B6", "38BDF8", "#FFF472B6", fx_style="aura", aura_pos=(560, 240, 420, 240)),
    "cn_05_ghost_in_shell":  _p("THERMOPTIC MAX",      (42, 34, 206),  "00F0FF", "22C55E", "#FF00F0FF", fx_style="blades"),
    "cn_06_cowboy_bebop":    _p("SWORDFISH BOOST",     (540, 26, 210), "F97316", "EF4444", "#FFF97316", fx_style="horology"),
    "cn_07_demon_slayer":    _p("WATER BREATHING",     (530, 34, 214), "38BDF8", "34EE8E", "#FF38BDF8", fx_style="aura", aura_pos=(60, 260, 380, 260)),
    "cn_08_attack_on_titan": _p("ODM FULL THRUST",     (42, 34, 210),  "F59E0B", "22C55E", "#FFF59E0B", fx_style="reticle"),
    "cn_09_one_piece_sunny": _p("GEAR FIFTH",          (40, 36, 176),  "2563EB", "DC2626", "#FFDC2626", fx_style="daylight"),
    "cn_10_dragon_ball_ui":  _p("ULTRA INSTINCT",      (522, 34, 210), "E2E8F0", "38BDF8", "#FF38BDF8", fx_style="aura", aura_pos=(60, 120, 380, 340)),
    "cn_11_naruto_rasengan": _p("SAGE OVERDRIVE",      (42, 34, 208),  "38BDF8", "F97316", "#FFF97316", fx_style="aura", aura_pos=(580, 160, 380, 280)),
    "cn_12_bleach_bankai":   _p("BANKAI RELEASE",      (526, 34, 206), "EF4444", "F8FAFC", "#FFEF4444", fx_style="aura", aura_pos=(90, 180, 360, 320)),
    "cn_13_jjk_domain":      _p("INFINITE VOID",       (44, 34, 204),  "A855F7", "22D3EE", "#FFA855F7", fx_style="aura", aura_pos=(580, 140, 400, 320)),
    "cn_14_fullmetal_alchemy": _p("ALCHEMIST SURGE",   (518, 34, 212), "F59E0B", "EF4444", "#FFF59E0B", fx_style="horology"),
    "cn_15_chainsaw_man":    _p("CHAINSAW REV",        (518, 34, 204), "FF5722", "EF4444", "#FFFF5722", fx_style="blades"),
    "cn_16_gundam_freedom":  _p("FULL BURST MODE",     (548, 34, 210), "38BDF8", "FACC15", "#FFFACC15", fx_style="reticle"),
    "cn_17_code_geass":      _p("ZERO REQUIEM",        (42, 34, 202),  "E11D48", "A855F7", "#FFE11D48", fx_style="aura", aura_pos=(600, 140, 360, 340)),
    "cn_18_steins_gate":     _p("STEINS GATE 1.04",    (402, 10, 220), "FF9E2C", "FACC15", "#FFFF9E2C", fx_style="reticle"),
    "cn_19_violet_evergarden": _p("EVERGARDEN RUN",    (46, 34, 208),  "059669", "B45309", "#FFB45309", fx_style="daylight"),
    "cn_20_frieren_journey": _p("ERA METEOR",          (44, 34, 198),  "2DD4BF", "FDE68A", "#FFFDE68A", fx_style="aura", aura_pos=(560, 150, 400, 260)),
    "cn_21_ne_zha_fire":     _p("FIRE WHEEL MAX",      (44, 34, 206),  "EF4444", "F59E0B", "#FFF59E0B", fx_style="aura", aura_pos=(580, 180, 380, 320)),
    "cn_22_white_snake":     _p("JADE SERPENT",        (44, 34, 198),  "10B981", "E2E8F0", "#FF10B981", fx_style="poetic"),
    "cn_23_big_fish_begonia": _p("KUN SKY VOYAGE",     (522, 34, 206), "FB7185", "F59E0B", "#FFF59E0B", fx_style="aura", aura_pos=(60, 160, 380, 320)),
    "cn_24_arcane_piltover": _p("HEXTECH OVERLOAD",    (522, 34, 214), "D4AF37", "38BDF8", "#FFD4AF37", fx_style="horology"),
    "cn_25_spiderverse":     _p("LEAP OF FAITH",       (522, 34, 202), "EC4899", "00F0FF", "#FFEC4899", fx_style="blades"),
    # ------------------------------------------------------------------ cinema_50 (Movies cn_26..50)
    "cn_26_interstellar":    _p("ENDURANCE WARP",      (546, 34, 208), "F59E0B", "F8FAFC", "#FFF59E0B", fx_style="reticle"),
    "cn_27_blade_runner_2049": _p("SPINNER 2049",      (522, 34, 196), "F97316", "38BDF8", "#FFF97316", fx_style="reticle"),
    "cn_28_iron_man_jarvis": _p("MARK 85 OVERDRIVE",   (402, 10, 220), "00F0FF", "F59E0B", "#FFF59E0B", fx_style="reticle"),
    "cn_29_batman_gotham":   _p("AFTERBURNER ENG",     (42, 34, 210),  "F59E0B", "38BDF8", "#FFF59E0B", fx_style="reticle"),
    "cn_30_inception_totem": _p("LIMBO DEPTH",         (42, 34, 198),  "D4AF37", "94A3B8", "#FFD4AF37", fx_style="horology"),
    "cn_31_avatar_pandora":  _p("EYWA LINK",           (44, 34, 194),  "22D3EE", "C084FC", "#FF22D3EE", fx_style="aura", aura_pos=(560, 180, 420, 320)),
    "cn_32_star_wars_hyper": _p("HYPERSPACE JUMP",     (402, 10, 220), "38BDF8", "F59E0B", "#FFF59E0B", fx_style="reticle"),
    "cn_33_mad_max_fury":    _p("V8 INTERCEPTOR",      (402, 10, 220), "F97316", "EF4444", "#FFF97316", fx_style="blades"),
    "cn_34_back_to_future":  _p("88 MPH FLUX",         (402, 10, 210), "00F0FF", "F97316", "#FFF97316", fx_style="blades"),
    "cn_35_fast_furious_tokyo": _p("NITROUS DRIFT",    (42, 34, 204),  "F97316", "38BDF8", "#FFF97316", fx_style="blades"),
    "cn_36_top_gun_maverick": _p("MACH 10 BURN",       (402, 10, 210), "34EE8E", "FBBF24", "#FFFBBF24", fx_style="reticle"),
    "cn_37_pacific_rim":     _p("DRIFT SYNC 100",      (526, 34, 208), "F97316", "38BDF8", "#FFF97316", fx_style="blades"),
    "cn_38_transformers_prime": _p("ENERGON SURGE",    (40, 34, 204),  "3B82F6", "EF4444", "#FFEF4444", fx_style="blades"),
    "cn_39_john_wick":       _p("BABA YAGA",           (46, 34, 196),  "EC4899", "38BDF8", "#FFEC4899", fx_style="aura", aura_pos=(600, 160, 360, 320)),
    "cn_40_james_bond_007":  _p("Q-BRANCH BOOST",      (540, 26, 210), "E2E8F0", "EF4444", "#FFEF4444", fx_style="horology"),
    "cn_41_jurassic_park":   _p("APEX PREDATOR",       (42, 34, 204),  "F59E0B", "EF4444", "#FFF59E0B", fx_style="poetic"),
    "cn_42_lord_of_rings":   _p("ONE RING FLAME",      (522, 34, 206), "F59E0B", "EA580C", "#FFF59E0B", fx_style="aura", aura_pos=(80, 220, 360, 260)),
    "cn_43_harry_potter_express": _p("EXPRESS FULL",   (42, 28, 204),  "D4AF37", "DC2626", "#FFD4AF37", fx_style="horology"),
    "cn_44_pirates_pearl":   _p("BLACK PEARL",         (42, 34, 198),  "2DD4BF", "F59E0B", "#FFF59E0B", fx_style="poetic"),
    "cn_45_titanic_starlight": _p("FULL AHEAD",        (556, 28, 196), "D4AF37", "38BDF8", "#FFD4AF37", fx_style="horology"),
    "cn_46_ready_player_one": _p("OASIS OVERDRIVE",    (402, 10, 214), "00F0FF", "EC4899", "#FFEC4899", fx_style="blades"),
    "cn_47_godzilla_atomic": _p("ATOMIC BREATH",       (508, 34, 206), "38BDF8", "60A5FA", "#FF38BDF8", fx_style="aura", aura_pos=(70, 140, 360, 320)),
    "cn_48_alien_nostromo":  _p("NOSTROMO ALERT",      (402, 10, 214), "34EE8E", "F59E0B", "#FFF59E0B", fx_style="reticle"),
    "cn_49_2001_odyssey":    _p("HAL 9000 CORE",       (526, 34, 206), "EF4444", "F8FAFC", "#FFEF4444", fx_style="reticle"),
    "cn_50_grand_budapest":  _p("CONCIERGE EXPRESS",   (402, 10, 220), "9D174D", "0F766E", "#FF9D174D", fx_style="daylight"),
}


def inject_motion_fx(theme: dict[str, Any], tid: str) -> None:
    """Attach Motion-FX v2 dynamic layers, bidirectional regen bars, RPM shift cues & state badges."""
    prof = MOTION_PROFILES[tid]
    is_light = bool(theme.get("is_light", False))
    elements: list[dict[str, Any]] = theme["canvas_elements"]

    sport_rgb = prof["sport_rgb"]
    boost_rgb = prof["boost_rgb"]
    fx_style = prof["fx_style"] if not is_light else "daylight"

    # Upgrade to Schema v4 interactive 5-page + state-transition & kinetic FX contract
    theme["schema_version"] = 4
    trans = theme.get("transitions")
    if not isinstance(trans, dict):
        trans = {}
        theme["transitions"] = trans
    trans.setdefault("page_transition", "slide_fade")
    trans.setdefault("transition_ms", 200)
    trans.setdefault("focus_glide_ms", 55)
    trans.setdefault("enable_nitro_fx", True)
    trans.setdefault("enable_toast_anim", True)
    trans["fx_style"] = fx_style
    trans["enable_state_fx"] = True
    trans["enable_interactive_dock"] = True
    trans["fx_primary_color"] = f"#FF{sport_rgb}"
    trans["fx_secondary_color"] = f"#FF{boost_rgb}"
    trans["sport_tagline"] = str(prof["sport_tag"])[:48]

    # Avoid double-injection of canvas elements if called repeatedly on same dict
    if any(str(e.get("id", "")).startswith("fx_") for e in elements):
        return
    bx, by, bw = prof["badge_pos"]
    bx = max(12, min(1024 - bw - 12, int(bx)))
    by = max(4, min(596 - 28, int(by)))

    # 0. Synchronize boot animation logo & UI chrome accent to story signature
    if "boot_anim" in theme:
        theme["boot_anim"]["logo_text"] = prof["sport_tag"]
        theme["boot_anim"]["primary_color"] = f"#FF{sport_rgb}"
        theme["boot_anim"]["secondary_color"] = f"#FF{boost_rgb}"
    if "ui_chrome" in theme:
        theme["ui_chrome"]["accent_fixed"] = f"#FF{sport_rgb}"

    # 1. Upgrade primary speedometer (3-tier warning escalation) + horizontal power bars (bi-directional KERS)
    regen_fg = "#FF15803D" if is_light else "#FF34EE8E"
    for e in elements:
        if e.get("kind") == "big_number" and e.get("bind") == "speed_kmh":
            if float(e.get("warn_val", 0.0)) <= 0.1:
                e["warn_val"] = 80.0
                e["red_val"] = 98.0
                e["warn_color"] = prof["warn_spd_hex"]
                e["red_color"] = "#FFEF4444"
        elif (
            e.get("kind") == "bar"
            and e.get("bind") == "power_w"
            and not bool(e.get("vertical", False))
            and float(e.get("min_val", 0.0)) >= 0.0
            and float(e.get("max_val", 0.0)) > 1000.0
        ):
            e["min_val"] = -2000.0
            e["border_color"] = regen_fg

    pill_bg = "#ECFFFFFF" if is_light else "#B8080C14"
    park_pill_bg = "#FAFFFFFF" if is_light else "#EE080C14"
    chg_pill_bg = "#FAFFFFFF" if is_light else "#F2061218"
    park_fg = "#FFD97706" if is_light else "#FFF59E0B"
    chg_fg = "#FF0284C7" if is_light else "#FF22D3EE"
    cruise_fg = "#FF0284C7" if is_light else "#FF22D3EE"
    tt_bg_on = "#E4FFFFFF" if is_light else "#C8080C14"

    # 2. Story-Matched Motion System (`fx_style`)
    if fx_style == "daylight":
        elements.extend([
            el("fx_sp_edge_l", "rect", visible_when="driving_mode==1", x=0, y=56, w=5, h=488, radius=0, bg_color=f"#FF{sport_rgb}", border_color="#00000000", z_index=14),
            el("fx_sp_edge_r", "rect", visible_when="driving_mode==1", x=1019, y=56, w=5, h=488, radius=0, bg_color=f"#FF{sport_rgb}", border_color="#00000000", z_index=14),
            el("fx_rpm_shift", "rect", visible_when="motor_rpm>=900", x=362, y=0, w=300, h=4, radius=0, bg_color=f"#FF{boost_rgb}", border_color="#00000000", z_index=14),
            el("fx_bst_top", "rect", visible_when="power_w>=2800", x=180, y=0, w=664, h=4, radius=0, bg_color=f"#FF{boost_rgb}", border_color="#00000000", z_index=13),
            el("fx_bst_bot", "rect", visible_when="power_w>=2800", x=180, y=596, w=664, h=4, radius=0, bg_color=f"#FF{boost_rgb}", border_color="#00000000", z_index=14),
            el("fx_reg_bot", "rect", visible_when="power_w<-50", x=220, y=596, w=584, h=4, radius=0, bg_color=regen_fg, border_color="#00000000", z_index=14),
            el("fx_prk_bot", "rect", visible_when="gear==0", x=260, y=596, w=504, h=4, radius=0, bg_color=park_fg, border_color="#00000000", z_index=14),
            el("fx_chg_bot", "rect", visible_when="lamp_charging", x=260, y=596, w=504, h=4, radius=0, bg_color=chg_fg, border_color="#00000000", z_index=15),
        ])
    elif fx_style == "blades":
        elements.extend([
            el("fx_sp_glow_l", "glow", visible_when="driving_mode==1", x=0, y=60, w=34, h=480, color=f"#88{sport_rgb}", z_index=2),
            el("fx_sp_glow_r", "glow", visible_when="driving_mode==1", x=990, y=60, w=34, h=480, color=f"#88{sport_rgb}", z_index=2),
            el("fx_sp_blade_l", "line", visible_when="driving_mode==1", x=2, y=92, w=3, h=416, thickness=3, vertical=True, color=f"#EE{sport_rgb}", z_index=14),
            el("fx_sp_blade_r", "line", visible_when="driving_mode==1", x=1019, y=92, w=3, h=416, thickness=3, vertical=True, color=f"#EE{sport_rgb}", z_index=14),
            el("fx_spd_rush_l", "line", visible_when="speed_kmh>=55", x=10, y=180, w=2, h=240, thickness=2, vertical=True, color=f"#AA{boost_rgb}", z_index=14),
            el("fx_spd_rush_r", "line", visible_when="speed_kmh>=55", x=1012, y=180, w=2, h=240, thickness=2, vertical=True, color=f"#AA{boost_rgb}", z_index=14),
            el("fx_rpm_shift", "rect", visible_when="motor_rpm>=900", x=362, y=0, w=300, h=4, radius=2, bg_color=f"#EE{boost_rgb}", border_color="#00000000", z_index=14),
            el("fx_bst_glow_t", "glow", visible_when="power_w>=2800", x=160, y=0, w=704, h=26, color=f"#78{boost_rgb}", z_index=3),
            el("fx_bst_glow_b", "glow", visible_when="power_w>=2800", x=160, y=566, w=704, h=34, color=f"#80{boost_rgb}", z_index=3),
            el("fx_bst_line_b", "line", visible_when="power_w>=2800", x=220, y=596, w=584, h=2, thickness=2, color=f"#DD{boost_rgb}", z_index=14),
            el("fx_reg_glow_b", "glow", visible_when="power_w<-50", x=160, y=558, w=704, h=42, color="#7010B981", z_index=3),
            el("fx_reg_line_b", "line", visible_when="power_w<-50", x=220, y=596, w=584, h=2, thickness=2, color="#DD34EE8E", z_index=14),
            el("fx_prk_glow_b", "glow", visible_when="gear==0", x=240, y=566, w=544, h=34, color="#50F59E0B", z_index=3),
            el("fx_chg_glow_b", "glow", visible_when="lamp_charging", x=200, y=554, w=624, h=46, color="#7222D3EE", z_index=4),
        ])
    elif fx_style == "reticle":
        elements.extend([
            el("fx_ret_tl", "line", visible_when="driving_mode==1", x=10, y=30, w=42, h=2, thickness=2, color=f"#CC{sport_rgb}", z_index=14),
            el("fx_ret_tr", "line", visible_when="driving_mode==1", x=972, y=30, w=42, h=2, thickness=2, color=f"#CC{sport_rgb}", z_index=14),
            el("fx_ret_bl", "line", visible_when="driving_mode==1", x=10, y=592, w=42, h=2, thickness=2, color=f"#CC{sport_rgb}", z_index=14),
            el("fx_ret_br", "line", visible_when="driving_mode==1", x=972, y=592, w=42, h=2, thickness=2, color=f"#CC{sport_rgb}", z_index=14),
            el("fx_ret_lock_l", "line", visible_when="speed_kmh>=55", x=6, y=240, w=3, h=120, thickness=3, vertical=True, color=f"#DD{boost_rgb}", z_index=14),
            el("fx_ret_lock_r", "line", visible_when="speed_kmh>=55", x=1015, y=240, w=3, h=120, thickness=3, vertical=True, color=f"#DD{boost_rgb}", z_index=14),
            el("fx_rpm_shift", "rect", visible_when="motor_rpm>=900", x=362, y=0, w=300, h=4, radius=2, bg_color=f"#EE{boost_rgb}", border_color="#00000000", z_index=14),
            el("fx_bst_glow_t", "glow", visible_when="power_w>=2800", x=180, y=0, w=664, h=24, color=f"#70{boost_rgb}", z_index=3),
            el("fx_bst_glow_b", "glow", visible_when="power_w>=2800", x=180, y=566, w=664, h=34, color=f"#78{boost_rgb}", z_index=3),
            el("fx_bst_line_b", "line", visible_when="power_w>=2800", x=260, y=596, w=504, h=2, thickness=2, color=f"#DD{boost_rgb}", z_index=14),
            el("fx_reg_glow_b", "glow", visible_when="power_w<-50", x=180, y=560, w=664, h=40, color="#6C10B981", z_index=3),
            el("fx_reg_line_b", "line", visible_when="power_w<-50", x=240, y=596, w=544, h=2, thickness=2, color="#DD34EE8E", z_index=14),
            el("fx_prk_glow_b", "glow", visible_when="gear==0", x=240, y=566, w=544, h=34, color="#50F59E0B", z_index=3),
            el("fx_chg_glow_b", "glow", visible_when="lamp_charging", x=200, y=554, w=624, h=46, color="#7222D3EE", z_index=4),
        ])
    elif fx_style == "aura":
        elements.extend([
            el("fx_sp_glow_l", "glow", visible_when="driving_mode==1", x=0, y=80, w=48, h=440, color=f"#78{sport_rgb}", z_index=2),
            el("fx_sp_glow_r", "glow", visible_when="driving_mode==1", x=976, y=80, w=48, h=440, color=f"#78{sport_rgb}", z_index=2),
        ])
        if prof["aura_pos"] is not None:
            ax, ay, aw, ah = prof["aura_pos"]
            elements.append(el("fx_aura_core", "glow", visible_when="speed_kmh>=55", x=ax, y=ay, w=aw, h=ah, color=f"#48{sport_rgb}", z_index=2))
        elements.extend([
            el("fx_rpm_shift", "rect", visible_when="motor_rpm>=900", x=372, y=0, w=280, h=4, radius=2, bg_color=f"#DD{boost_rgb}", border_color="#00000000", z_index=14),
            el("fx_bst_glow_t", "glow", visible_when="power_w>=2800", x=140, y=0, w=744, h=30, color=f"#78{boost_rgb}", z_index=3),
            el("fx_bst_glow_b", "glow", visible_when="power_w>=2800", x=140, y=558, w=744, h=42, color=f"#84{boost_rgb}", z_index=3),
            el("fx_bst_line_b", "line", visible_when="power_w>=2800", x=220, y=596, w=584, h=2, thickness=2, color=f"#DD{boost_rgb}", z_index=14),
            el("fx_reg_glow_b", "glow", visible_when="power_w<-50", x=160, y=558, w=704, h=42, color="#7210B981", z_index=3),
            el("fx_reg_line_b", "line", visible_when="power_w<-50", x=220, y=596, w=584, h=2, thickness=2, color="#DD34EE8E", z_index=14),
            el("fx_prk_glow_b", "glow", visible_when="gear==0", x=240, y=566, w=544, h=34, color="#50F59E0B", z_index=3),
            el("fx_chg_glow_b", "glow", visible_when="lamp_charging", x=200, y=554, w=624, h=46, color="#7222D3EE", z_index=4),
        ])
    elif fx_style == "horology":
        elements.extend([
            el("fx_hor_top", "line", visible_when="driving_mode==1", x=190, y=2, w=644, h=2, thickness=2, color=f"#99{sport_rgb}", z_index=14),
            el("fx_hor_bot", "line", visible_when="driving_mode==1", x=190, y=594, w=644, h=2, thickness=2, color=f"#88{sport_rgb}", z_index=14),
            el("fx_rpm_shift", "rect", visible_when="motor_rpm>=900", x=372, y=0, w=280, h=4, radius=2, bg_color=f"#EE{boost_rgb}", border_color="#00000000", z_index=14),
            el("fx_bst_glow_b", "glow", visible_when="power_w>=2800", x=220, y=566, w=584, h=34, color=f"#64{boost_rgb}", z_index=3),
            el("fx_bst_line_b", "line", visible_when="power_w>=2800", x=260, y=596, w=504, h=2, thickness=2, color=f"#CC{boost_rgb}", z_index=14),
            el("fx_reg_glow_b", "glow", visible_when="power_w<-50", x=220, y=566, w=584, h=34, color="#5810B981", z_index=3),
            el("fx_reg_line_b", "line", visible_when="power_w<-50", x=260, y=596, w=504, h=2, thickness=2, color="#CC34EE8E", z_index=14),
            el("fx_prk_glow_b", "glow", visible_when="gear==0", x=260, y=568, w=504, h=32, color="#48F59E0B", z_index=3),
            el("fx_chg_glow_b", "glow", visible_when="lamp_charging", x=220, y=558, w=584, h=42, color="#6822D3EE", z_index=4),
        ])
    else:  # "poetic"
        elements.extend([
            el("fx_poe_glow_l", "glow", visible_when="driving_mode==1", x=0, y=460, w=240, h=140, color=f"#52{sport_rgb}", z_index=2),
            el("fx_poe_glow_r", "glow", visible_when="driving_mode==1", x=784, y=460, w=240, h=140, color=f"#52{sport_rgb}", z_index=2),
            el("fx_bst_glow_b", "glow", visible_when="power_w>=2800", x=180, y=562, w=664, h=38, color=f"#66{boost_rgb}", z_index=3),
            el("fx_bst_line_b", "line", visible_when="power_w>=2800", x=260, y=596, w=504, h=2, thickness=1.5, color=f"#B8{boost_rgb}", z_index=14),
            el("fx_reg_glow_b", "glow", visible_when="power_w<-50", x=200, y=562, w=624, h=38, color="#6010B981", z_index=3),
            el("fx_reg_line_b", "line", visible_when="power_w<-50", x=260, y=596, w=504, h=2, thickness=1.5, color="#B834EE8E", z_index=14),
            el("fx_prk_glow_b", "glow", visible_when="gear==0", x=260, y=568, w=504, h=32, color="#48F59E0B", z_index=3),
            el("fx_chg_glow_b", "glow", visible_when="lamp_charging", x=220, y=558, w=584, h=42, color="#6822D3EE", z_index=4),
        ])

    # 3. Priority-Ordered Dynamic State Badges (CHARGE z=17 > PARK z=16 > REGEN z=15 / BOOST z=15)
    elements.extend([
        el(
            "fx_bst_badge",
            "pill",
            visible_when="power_w>=2800",
            label=prof["sport_tag"],
            x=bx, y=by, w=bw, h=28, radius=14, font_size=13,
            color=f"#FF{sport_rgb}", bg_color=pill_bg, border_color=f"#AA{sport_rgb}", z_index=15,
        ),
        el(
            "fx_reg_badge",
            "pill",
            visible_when="power_w<-50",
            label="REGEN // KERS",
            x=bx, y=by, w=bw, h=28, radius=14, font_size=13,
            color=regen_fg, bg_color=pill_bg, border_color=regen_fg if is_light else "#9934EE8E", z_index=15,
        ),
        el(
            "fx_prk_badge",
            "pill",
            visible_when="gear==0",
            label="PARK // STANDBY",
            x=bx, y=by, w=bw, h=28, radius=14, font_size=13,
            color=park_fg, bg_color=park_pill_bg, border_color="#AAD97706" if is_light else "#88F59E0B", z_index=16,
        ),
        el(
            "fx_chg_badge",
            "pill",
            visible_when="lamp_charging",
            label="CHARGING // AC",
            x=bx, y=by, w=bw, h=28, radius=14, font_size=13,
            color=chg_fg, bg_color=chg_pill_bg, border_color="#AA0284C7" if is_light else "#AA22D3EE", z_index=17,
        ),
    ])

    # 4. Smart Auto-Hiding Top Gutter Telltales (bg_color=0 => 100% invisible when OFF)
    lx = prof["telltale_l_x"]
    bx_t = prof["beam_x"]
    crx = prof["cruise_x"]
    cx_t = prof["chg_x"]
    elements.extend([
        el("fx_tt_turn_l", "telltale", bind="lamp_turn_left",  label="LEFT",    x=lx,   y=4, w=70, h=20, radius=10, color="#FF22C55E", bg_color="#00000000", border_color=tt_bg_on, z_index=18),
        el("fx_tt_beam",   "telltale", bind="lamp_high_beam",  label="BEAM",    x=bx_t, y=4, w=74, h=20, radius=10, color="#FF38BDF8", bg_color="#00000000", border_color=tt_bg_on, z_index=18),
        el("fx_tt_cruise", "telltale", bind="lamp_cruise",     label="CRUISE",  x=crx,  y=4, w=82, h=20, radius=10, color=cruise_fg,   bg_color="#00000000", border_color=tt_bg_on, z_index=18),
        el("fx_tt_chg",    "telltale", bind="lamp_charging",   label="CHARGE",  x=cx_t, y=4, w=84, h=20, radius=10, color=chg_fg,      bg_color="#00000000", border_color=tt_bg_on, z_index=18),
        el("fx_tt_lowbat", "telltale", bind="lamp_low_batt",   label="LOW BAT", x=738,  y=4, w=94, h=20, radius=10, color="#FFEF4444", bg_color="#00000000", border_color=tt_bg_on, z_index=18),
        el("fx_tt_stand",  "telltale", bind="lamp_side_stand", label="STAND",   x=840,  y=4, w=82, h=20, radius=10, color=park_fg,     bg_color="#00000000", border_color=tt_bg_on, z_index=18),
        el("fx_tt_turn_r", "telltale", bind="lamp_turn_right", label="RIGHT",   x=930,  y=4, w=76, h=20, radius=10, color="#FF22C55E", bg_color="#00000000", border_color=tt_bg_on, z_index=18),
    ])

    assert len(elements) <= MAX_CANVAS_ELEMENTS, (
        f"{tid}: canvas_elements ({len(elements)}) exceeds firmware limit {MAX_CANVAS_ELEMENTS}"
    )
