pub mod anim;
pub mod package;
pub mod protocol;
pub mod schema;
pub mod telemetry;

#[cfg(test)]
mod tests {
    use super::anim::ReactiveAnimState;
    use super::package::{build_ztheme_bytes, unpack_ztheme_bytes};
    use super::protocol::{read_msg_frame, write_msg_frame, list_themes, select_theme, push_theme, MSG_THEME_LIST_REQ, MSG_THEME_LIST_ACK, MSG_THEME_SELECT_REQ, MSG_THEME_SELECT_ACK, MSG_THEME_PUSH_START, MSG_THEME_PUSH_START_ACK, MSG_THEME_PUSH_DATA, MSG_THEME_PUSH_END, MSG_THEME_PUSH_END_ACK};
    use super::schema::ThemeSpec;
    use super::telemetry::{Ae5iTelemetry, ScenarioPreset};
    use std::net::TcpListener;
    use std::thread;

    #[test]
    fn preset_themes_validate_and_roundtrip_ztheme() {
        for t in ThemeSpec::preset_library() {
            t.validate().expect("preset theme must validate");
            let built = build_ztheme_bytes(&t, None, None).expect("pack ztheme");
            let unpacked = unpack_ztheme_bytes(&built.zip_bytes).expect("unpack ztheme");
            assert_eq!(unpacked.theme.id, t.id);
            assert_eq!(unpacked.theme.layout, t.layout);
            assert_eq!(unpacked.theme.custom_widgets.len(), t.custom_widgets.len());
            assert_eq!(unpacked.theme.canvas_elements.len(), t.canvas_elements.len());
        }
    }

    #[test]
    fn schema_v3_custom_canvas_assets_roundtrip() {
        use super::package::build_ztheme_v3_bytes;
        use super::schema::CanvasElementSpec;
        use std::collections::BTreeMap;

        let mut t = ThemeSpec::custom_canvas_horizon();
        t.canvas_elements.push(CanvasElementSpec {
            id: "badge_img".into(),
            kind: "image".into(),
            asset: "assets/badge.png".into(),
            x: 20.0,
            y: 70.0,
            w: 64.0,
            h: 64.0,
            ..Default::default()
        });
        let fake_png = vec![0x89, b'P', b'N', b'G', b'\r', b'\n', 0x1A, b'\n', 0, 0, 0, 0];
        let mut assets = BTreeMap::new();
        assets.insert("assets/badge.png".to_string(), fake_png.clone());

        let built = build_ztheme_v3_bytes(&t, None, None, None, &assets).expect("pack v4");
        assert_eq!(built.theme.schema_version, 4);
        assert!(built.theme.transitions.enable_interactive_dock);
        assert_eq!(built.theme.transitions.fx_style, "aura");
        let unpacked = unpack_ztheme_bytes(&built.zip_bytes).expect("unpack v4");
        assert_eq!(unpacked.theme.schema_version, 4);
        assert_eq!(unpacked.assets.get("assets/badge.png"), Some(&fake_png));
    }

    #[test]
    fn schema_v3_1_mecha_and_wcag_contrast() {
        use super::schema::wcag_contrast_ratio;

        let mecha = ThemeSpec::custom_canvas_mecha();
        mecha.validate().expect("canvas_mecha must validate");
        assert_eq!(mecha.layout, "custom_canvas");
        assert!(mecha.canvas_elements.iter().any(|e| e.kind == "chamfer_rect"));
        assert!(mecha.canvas_elements.iter().any(|e| e.kind == "dial_ticks"));
        assert!(mecha.canvas_elements.iter().any(|e| e.kind == "glow"));

        let ratio = wcag_contrast_ratio(&mecha.speed_color, &mecha.bg_top).unwrap();
        assert!(ratio >= 3.0, "expected >= 3.0 contrast, got {ratio}");
        let bad = wcag_contrast_ratio("#090C12", "#070910").unwrap();
        assert!(bad < 3.0);
    }

    #[test]
    fn anim_state_boot_sweep_and_damping() {
        let mut anim = ReactiveAnimState::default();
        let st = Ae5iTelemetry::from_preset(ScenarioPreset::SportSprint);
        anim.snap_to("neon_cyber", &st);
        anim.trigger_boot_sweep();
        anim.step("neon_cyber", true, true, 0.25, &st);
        assert!(anim.boot_sweep > 0.2);
        for _ in 0..50 {
            anim.step("neon_cyber", true, true, 0.033, &st);
        }
        assert!(anim.boot_done);
        assert_eq!(anim.boot_sweep, 0.0);
    }

    #[test]
    fn protocol_loopback_list_select_push() {
        let listener = TcpListener::bind("127.0.0.1:0").unwrap();
        let port = listener.local_addr().unwrap().port();
        let srv = thread::spawn(move || {
            for _ in 0..3 {
                let (mut s, _) = listener.accept().unwrap();
                let (_f0, _f1, mt, _body) = read_msg_frame(&mut s).unwrap();
                if mt == MSG_THEME_LIST_REQ {
                    write_msg_frame(&mut s, 0, 2, MSG_THEME_LIST_ACK, br#"{"code":0,"active_id":"neon_cyber","firmware":"MiniDash v3","themes":[{"id":"neon_cyber","name":"N","layout":"neon_cyber","builtin":true}]}"#).unwrap();
                } else if mt == MSG_THEME_SELECT_REQ {
                    write_msg_frame(&mut s, 0, 2, MSG_THEME_SELECT_ACK, br#"{"code":0,"active_id":"apex_dial"}"#).unwrap();
                } else if mt == MSG_THEME_PUSH_START {
                    write_msg_frame(&mut s, 0, 2, MSG_THEME_PUSH_START_ACK, br#"{"code":0}"#).unwrap();
                    loop {
                        let (_, _, m2, _b2) = read_msg_frame(&mut s).unwrap();
                        if m2 == MSG_THEME_PUSH_END {
                            write_msg_frame(&mut s, 0, 2, MSG_THEME_PUSH_END_ACK, br#"{"code":0}"#).unwrap();
                            break;
                        } else {
                            assert_eq!(m2, MSG_THEME_PUSH_DATA);
                        }
                    }
                }
            }
        });

        let listed = list_themes("127.0.0.1", port).unwrap();
        assert_eq!(listed.active_id, "neon_cyber");
        select_theme("127.0.0.1", port, "apex_dial").unwrap();
        let built = build_ztheme_bytes(&ThemeSpec::custom_track_pro(), None, None).unwrap();
        let md5 = push_theme("127.0.0.1", port, "track_pro_custom", &built.zip_bytes, true).unwrap();
        assert_eq!(md5, built.md5_hex);
        srv.join().unwrap();
    }
}
