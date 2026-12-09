package com.zeeho.minidash.pusher;

import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;
import java.util.zip.ZipOutputStream;
import org.json.JSONArray;
import org.json.JSONObject;

public class ThemePackBuilder {
    public static class ThemeSummary {
        public String assetName;
        public String id;
        public String name;
        public String layout;
        public byte[] zipBytes;
        public Bitmap previewBmp;
    }

    public static String md5Hex(byte[] bytes) throws Exception {
        MessageDigest md = MessageDigest.getInstance("MD5");
        byte[] dig = md.digest(bytes);
        StringBuilder sb = new StringBuilder(dig.length * 2);
        for (byte b : dig) {
            sb.append(String.format("%02x", b & 0xFF));
        }
        return sb.toString();
    }

    public static ThemeSummary parseZtheme(String assetName, byte[] zipBytes) {
        ThemeSummary ts = new ThemeSummary();
        ts.assetName = assetName;
        ts.zipBytes = zipBytes;
        ts.id = assetName.replace(".ztheme", "");
        ts.name = ts.id;
        ts.layout = "hypermi";
        try (ZipInputStream zis = new ZipInputStream(new ByteArrayInputStream(zipBytes))) {
            ZipEntry e;
            while ((e = zis.getNextEntry()) != null) {
                String n = e.getName();
                if ("theme.json".equals(n)) {
                    byte[] raw = MiniDashClient.readAllBytes(zis);
                    JSONObject obj = new JSONObject(new String(raw, StandardCharsets.UTF_8));
                    ts.id = obj.optString("id", ts.id);
                    ts.name = obj.optString("name", ts.name);
                    ts.layout = obj.optString("layout", ts.layout);
                } else if ("preview.png".equals(n)) {
                    byte[] raw = MiniDashClient.readAllBytes(zis);
                    ts.previewBmp = BitmapFactory.decodeByteArray(raw, 0, raw.length);
                }
                zis.closeEntry();
            }
        } catch (Exception ignored) {
        }
        return ts;
    }

    public static byte[] scaleToDashboardPng(byte[] srcImageBytes) throws Exception {
        Bitmap src = BitmapFactory.decodeByteArray(srcImageBytes, 0, srcImageBytes.length);
        if (src == null) {
            throw new IllegalArgumentException("无法解码图片文件");
        }
        Bitmap scaled = Bitmap.createScaledBitmap(src, 1024, 600, true);
        ByteArrayOutputStream baos = new ByteArrayOutputStream();
        scaled.compress(Bitmap.CompressFormat.PNG, 100, baos);
        if (scaled != src) {
            scaled.recycle();
        }
        src.recycle();
        return baos.toByteArray();
    }

    public static byte[] buildCustomZtheme(
            String id,
            String name,
            String layout,
            String bootStyle,
            String bgTop,
            String bgBottom,
            String accentCyan,
            String speedColor,
            byte[] optionalBgPng) throws Exception {
        JSONObject obj = new JSONObject();
        obj.put("schema_version", 2);
        obj.put("id", id);
        obj.put("name", name);
        obj.put("layout", layout);
        obj.put("author", "MobileStudio");
        obj.put("subtitle", "Android 移动端 v2 定制主题");
        obj.put("bg_top", bgTop);
        obj.put("bg_bottom", bgBottom);
        obj.put("surface_fill", "#CC101B2E");
        obj.put("text_primary", "#EEF6FF");
        obj.put("text_muted", "#94A3B8");
        obj.put("accent_cyan", accentCyan);
        obj.put("accent_green", "#39FF88");
        obj.put("accent_orange", "#FF9F43");
        obj.put("accent_red", "#FF4757");
        obj.put("accent_regen", "#00E5FF");
        obj.put("speed_color", speedColor);
        obj.put("speed_glow", accentCyan);
        obj.put("wallpaper_alpha", optionalBgPng != null ? 0.35 : 0.0);
        obj.put("wallpaper_dim", 0.60);
        obj.put("is_light", "daylight_clean".equals(layout));
        obj.put("show_boot_sweep", true);
        obj.put("enable_animations", true);

        boolean isLight = "daylight_clean".equals(layout);
        JSONObject chrome = new JSONObject();
        chrome.put("chrome_style", "hypermi".equals(layout) ? "hypermi_glass" : (isLight ? "daylight_card" : "cyber_dark"));
        chrome.put("bg_color", bgTop.length() == 7 ? ("#FF" + bgTop.substring(1)) : bgTop);
        chrome.put("topbar_bg", isLight ? "#F0FFFFFF" : "#E2080C14");
        chrome.put("card_bg", isLight ? "#E4FFFFFF" : "#AC0D121C");
        chrome.put("card_focus_bg", isLight ? "#FFF0F9FF" : "#D8151F2E");
        chrome.put("card_border", isLight ? "#300284C7" : "#2AFFFFFF");
        chrome.put("dock_bg", isLight ? "#DCE2E8F0" : "#760C121C");
        chrome.put("card_radius", 22.0);
        chrome.put("row_radius", 16.0);
        chrome.put("show_edge_pillars", !isLight);
        chrome.put("show_bottom_glow", !isLight);
        chrome.put("accent_mode", "drive_mode");
        chrome.put("accent_fixed", accentCyan.length() == 7 ? ("#FF" + accentCyan.substring(1)) : accentCyan);
        obj.put("ui_chrome", chrome);

        String resolvedBoot = (bootStyle == null || bootStyle.isEmpty())
                ? ("hypermi".equals(layout) ? "hypermi_wings" : "cyber_ignition")
                : bootStyle;
        int bootDur = "track_redline".equals(resolvedBoot) ? 1350
                : ("mecha_reactor".equals(resolvedBoot) || "warp_starfield".equals(resolvedBoot) ? 1300
                : ("cyber_ignition".equals(resolvedBoot) ? 1250
                : ("minimal_fade".equals(resolvedBoot) ? 950 : 1200)));

        JSONObject boot = new JSONObject();
        boot.put("enabled", !"none".equals(resolvedBoot));
        boot.put("style", resolvedBoot);
        boot.put("duration_ms", bootDur);
        boot.put("show_boot_sweep", true);
        boot.put("bg_color", bgTop.length() == 7 ? ("#FF" + bgTop.substring(1)) : bgTop);
        boot.put("primary_color", accentCyan.length() == 7 ? ("#FF" + accentCyan.substring(1)) : accentCyan);
        boot.put("secondary_color", "#FF34EE8E");
        boot.put("logo_text", "ZEEHO AE5i");
        boot.put("subtitle_text", name + " · MINIDASH V4");
        obj.put("boot_anim", boot);

        JSONObject trans = new JSONObject();
        trans.put("page_transition", "slide_fade");
        trans.put("transition_ms", 200);
        trans.put("focus_glide_ms", 55);
        trans.put("enable_nitro_fx", true);
        trans.put("enable_toast_anim", true);
        obj.put("transitions", trans);

        JSONObject dayPal = new JSONObject();
        dayPal.put("enabled", !isLight);
        dayPal.put("bg_top", "#EDF3F8");
        dayPal.put("bg_bottom", "#DCE5EF");
        dayPal.put("surface_fill", "#E8FFFFFF");
        dayPal.put("text_primary", "#0F172A");
        dayPal.put("text_muted", "#475569");
        dayPal.put("accent_cyan", "#0284C7");
        dayPal.put("wallpaper_dim", 0.25);
        obj.put("day_palette", dayPal);

        JSONArray widgets = new JSONArray();
        widgets.put(new JSONObject()
                .put("kind", "pill")
                .put("bind", "motor_temp_c")
                .put("label", "电机温度")
                .put("unit", "°C")
                .put("x", 430.0)
                .put("y", 456.0)
                .put("w", 164.0)
                .put("h", 32.0)
                .put("color", accentCyan)
                .put("font_size", 16));
        obj.put("custom_widgets", widgets);

        ByteArrayOutputStream baos = new ByteArrayOutputStream();
        try (ZipOutputStream zos = new ZipOutputStream(baos)) {
            zos.putNextEntry(new ZipEntry("theme.json"));
            zos.write(obj.toString(2).getBytes(StandardCharsets.UTF_8));
            zos.closeEntry();

            if (optionalBgPng != null) {
                zos.putNextEntry(new ZipEntry("bg.png"));
                zos.write(optionalBgPng);
                zos.closeEntry();
            }
        }
        return baos.toByteArray();
    }
}
