package com.zeeho.minidash.pusher;

import android.app.Activity;
import android.content.Intent;
import android.database.Cursor;
import android.graphics.Color;
import android.net.Uri;
import android.os.Bundle;
import android.provider.OpenableColumns;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.widget.ArrayAdapter;
import android.widget.Button;
import android.widget.EditText;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.ScrollView;
import android.widget.Spinner;
import android.widget.TextView;
import java.io.InputStream;
import java.text.SimpleDateFormat;
import java.util.ArrayList;
import java.util.Date;
import java.util.List;
import java.util.Locale;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import org.json.JSONArray;
import org.json.JSONObject;

public class MainActivity extends Activity {
    private static final int REQ_PICK_IMAGE = 1001;
    private static final int REQ_PICK_OTA = 1002;
    private static final int REQ_PICK_ZTHEME = 1003;

    private WifiSoftApConnector connector;
    private final ExecutorService ioExec = Executors.newSingleThreadExecutor();
    private final List<ThemePackBuilder.ThemeSummary> bundledThemes = new ArrayList<>();

    private EditText etSsid, etPass, etHost, etCustomId, etCustomName;
    private Spinner spLayout, spPalette, spBootStyle;
    private TextView tvConnStatus, tvRemoteList, tvProgressLabel, tvLogs;
    private ProgressBar progressBar;
    private LinearLayout galleryContainer, remoteThemesContainer;
    private final StringBuilder logBuf = new StringBuilder();

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        connector = new WifiSoftApConnector(this);
        loadBundledThemes();
        setContentView(buildUi());
        appendLog("已加载 " + bundledThemes.size() + " 套内置 .ztheme 主题包");
    }

    @Override
    protected void onDestroy() {
        super.onDestroy();
        connector.release();
        ioExec.shutdownNow();
    }

    private void loadBundledThemes() {
        bundledThemes.clear();
        try {
            String[] names = getAssets().list("themes");
            if (names != null) {
                for (String n : names) {
                    if (n.endsWith(".ztheme")) {
                        try (InputStream is = getAssets().open("themes/" + n)) {
                            byte[] raw = MiniDashClient.readAllBytes(is);
                            bundledThemes.add(ThemePackBuilder.parseZtheme(n, raw));
                        }
                    }
                }
            }
        } catch (Exception e) {
            appendLog("读取内置主题失败: " + e.getMessage());
        }
    }

    private View buildUi() {
        ScrollView scroll = new ScrollView(this);
        scroll.setBackgroundColor(Color.parseColor("#0B101B"));
        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        int pad = dp(14);
        root.setPadding(pad, pad, pad, pad);
        scroll.addView(root);

        TextView title = makeTitle("ZEEHO AE5i · MiniDash v3 主题与 OTA 推包助手", 20, "#38BDF8");
        root.addView(title);
        tvConnStatus = makeLabel("未连接热点（支持 Android & iOS 兼容 WPA2 SoftAP: ZEEHO-AE5I-AP）", "#94A3B8", 13);
        root.addView(tvConnStatus);

        // Card 1: SoftAP Connect
        LinearLayout apCard = makeCard();
        root.addView(apCard);
        apCard.addView(makeTitle("1. SoftAP 车机直连 (:10950 主题 / :10086 OTA)", 15, "#E2E8F0"));
        LinearLayout row1 = new LinearLayout(this);
        etSsid = makeInput("ZEEHO-AE5I-AP", "SSID");
        etPass = makeInput("88888888", "密码");
        etHost = makeInput("192.168.0.1", "IP");
        row1.addView(etSsid, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1.2f));
        row1.addView(etPass, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1.0f));
        row1.addView(etHost, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1.0f));
        apCard.addView(row1);

        LinearLayout btnRow = new LinearLayout(this);
        Button btnConnect = makeButton("直连热点", "#0EA5E9", v -> doConnect());
        Button btnQuery = makeButton("查询单槽状态", "#10B981", v -> doQueryRemote());
        btnRow.addView(btnConnect, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));
        btnRow.addView(btnQuery, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));
        apCard.addView(btnRow);
        LinearLayout slotRow = new LinearLayout(this);
        slotRow.addView(makeButton("实机预览开机动画", "#6366F1", v -> doPreviewBoot()),
                new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));
        slotRow.addView(makeButton("恢复出厂 HyperMI", "#F97316", v -> doResetDefault()),
                new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));
        apCard.addView(slotRow);
        apCard.addView(makeButton("打开车机 Web 控制台 (:8080)", "#0284C7", v -> openWebConsole()));
        tvRemoteList = makeLabel("车机主题列表：等待查询", "#CBD5E1", 12);
        apCard.addView(tvRemoteList);
        remoteThemesContainer = new LinearLayout(this);
        remoteThemesContainer.setOrientation(LinearLayout.VERTICAL);
        apCard.addView(remoteThemesContainer);

        // Card 2: Progress
        LinearLayout progCard = makeCard();
        root.addView(progCard);
        tvProgressLabel = makeLabel("传输进度: 空闲", "#38BDF8", 13);
        progressBar = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        progressBar.setMax(100);
        progCard.addView(tvProgressLabel);
        progCard.addView(progressBar);

        // Card 3: Gallery
        LinearLayout galCard = makeCard();
        root.addView(galCard);
        galCard.addView(makeTitle("2. 内置 & 外部 .ztheme 主题推送", 15, "#E2E8F0"));
        galCard.addView(makeButton("从手机选择外部 .ztheme 文件并推送", "#14B8A6", v -> pickZtheme()));
        galleryContainer = new LinearLayout(this);
        galleryContainer.setOrientation(LinearLayout.VERTICAL);
        galCard.addView(galleryContainer);
        populateGallery();

        // Card 4: Custom Composer
        LinearLayout compCard = makeCard();
        root.addView(compCard);
        compCard.addView(makeTitle("3. 移动端快速定制主题 & 相册壁纸 & 固件 OTA", 15, "#E2E8F0"));
        etCustomId = makeInput("mobile_custom_1", "主题 ID");
        etCustomName = makeInput("我的极核定制", "显示名称");
        compCard.addView(etCustomId);
        compCard.addView(etCustomName);

        spLayout = new Spinner(this);
        ArrayAdapter<String> layAd = new ArrayAdapter<>(this, android.R.layout.simple_spinner_dropdown_item,
                new String[]{"hypermi", "neon_cyber", "apex_dial", "warp_hud", "daylight_clean", "minimal_pure"});
        spLayout.setAdapter(layAd);
        spLayout.setBackgroundColor(Color.parseColor("#1E293B"));
        compCard.addView(spLayout);

        spPalette = new Spinner(this);
        ArrayAdapter<String> palAd = new ArrayAdapter<>(this, android.R.layout.simple_spinner_dropdown_item,
                new String[]{"Cyber 冰蓝 (#1EE0FF)", "Track 赛道红 (#F43F5E)", "Eco 萤火绿 (#39FF88)", "Daylight 晴日白 (#0284C7)"});
        spPalette.setAdapter(palAd);
        spPalette.setBackgroundColor(Color.parseColor("#1E293B"));
        compCard.addView(spPalette);

        spBootStyle = new Spinner(this);
        ArrayAdapter<String> bootAd = new ArrayAdapter<>(this, android.R.layout.simple_spinner_dropdown_item,
                new String[]{
                        "hypermi_wings", "cyber_ignition", "mecha_reactor", "track_redline",
                        "warp_starfield", "logo_pulse", "minimal_fade", "none"
                });
        spBootStyle.setAdapter(bootAd);
        spBootStyle.setBackgroundColor(Color.parseColor("#1E293B"));
        compCard.addView(spBootStyle);

        compCard.addView(makeButton("编译自定义 .ztheme 并推送车机", "#8B5CF6", v -> doBuildAndPushCustom()));
        compCard.addView(makeButton("从相册选择壁纸 -> 缩放 1024x600 推送 (:10950)", "#F59E0B", v -> pickImage()));
        compCard.addView(makeButton("选择 GEMINI_PACK.BIN -> 推送固件并触发 OTA (:10086)", "#EF4444", v -> pickOtaPack()));

        // Card 5: Logs
        LinearLayout logCard = makeCard();
        root.addView(logCard);
        logCard.addView(makeTitle("实时日志", 14, "#94A3B8"));
        tvLogs = makeLabel("", "#94A3B8", 11);
        logCard.addView(tvLogs);

        return scroll;
    }

    private void populateGallery() {
        galleryContainer.removeAllViews();
        for (ThemePackBuilder.ThemeSummary ts : bundledThemes) {
            LinearLayout item = new LinearLayout(this);
            item.setOrientation(LinearLayout.VERTICAL);
            item.setBackgroundColor(Color.parseColor("#182234"));
            item.setPadding(dp(10), dp(10), dp(10), dp(10));
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
            lp.topMargin = dp(8);
            item.setLayoutParams(lp);

            if (ts.previewBmp != null) {
                ImageView iv = new ImageView(this);
                iv.setImageBitmap(ts.previewBmp);
                iv.setAdjustViewBounds(true);
                iv.setScaleType(ImageView.ScaleType.FIT_CENTER);
                item.addView(iv);
            }
            item.addView(makeLabel(ts.name + "  [" + ts.id + " · " + ts.layout + "] (" + ts.zipBytes.length + " B)", "#F8FAFC", 13));

            LinearLayout actions = new LinearLayout(this);
            actions.addView(makeButton("推送并替换当前主题", "#06B6D4", v -> doPushBundled(ts)),
                    new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));
            item.addView(actions);
            galleryContainer.addView(item);
        }
    }

    private void doConnect() {
        String ssid = etSsid.getText().toString().trim();
        String pass = etPass.getText().toString().trim();
        ioExec.execute(() -> {
            boolean ok = connector.connectBlocking(ssid, pass, 25, this::appendLog);
            runOnUiThread(() -> tvConnStatus.setText(ok ? ("已连接热点 " + ssid) : "连接失败，请确认车机已开机且处于 SoftAP 模式"));
        });
    }

    private void openWebConsole() {
        String host = etHost.getText().toString().trim();
        if (host.isEmpty()) host = "192.168.0.1";
        try {
            startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse("http://" + host + ":8080")));
        } catch (Exception e) {
            appendLog("打开浏览器失败: " + e.getMessage());
        }
    }

    private void doQueryRemote() {
        String host = etHost.getText().toString().trim();
        ioExec.execute(() -> {
            try {
                JSONObject resp = MiniDashClient.listThemes(connector, host, 10950);
                String active = resp.optString("active_id", "");
                JSONArray arr = resp.optJSONArray("themes");
                appendLog("查询主题列表成功，共 " + (arr == null ? 0 : arr.length()) + " 套");
                runOnUiThread(() -> {
                    String mode = resp.optString("mode", "single_slot");
                    int ver = resp.optInt("schema_version", 2);
                    tvRemoteList.setText("单主题槽位 (" + mode + " v" + ver + ") · 当前激活: " + active);
                    remoteThemesContainer.removeAllViews();
                    if (arr == null) return;
                    for (int i = 0; i < arr.length(); i++) {
                        JSONObject t = arr.optJSONObject(i);
                        if (t == null) continue;
                        String id = t.optString("id");
                        String name = t.optString("name", id);
                        boolean builtin = t.optBoolean("builtin", false);
                        LinearLayout r = new LinearLayout(this);
                        r.setOrientation(LinearLayout.HORIZONTAL);
                        r.setGravity(Gravity.CENTER_VERTICAL);
                        r.setPadding(0, dp(4), 0, dp(4));
                        TextView lb = makeLabel("★ " + name + " (" + id + ")", "#39E58C", 12);
                        r.addView(lb, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1.8f));
                        if (!builtin) {
                            r.addView(makeButton("恢复默认", "#DC2626", v -> doResetDefault()),
                                    new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 0.8f));
                        }
                        remoteThemesContainer.addView(r);
                    }
                });
            } catch (Exception e) {
                appendLog("查询失败: " + e.getMessage());
            }
        });
    }

    private void doResetDefault() {
        String host = etHost.getText().toString().trim();
        ioExec.execute(() -> {
            try {
                MiniDashClient.resetTheme(connector, host, 10950);
                appendLog("已恢复车机为出厂默认主题 HyperMI");
                doQueryRemote();
            } catch (Exception e) {
                appendLog("恢复默认失败: " + e.getMessage());
            }
        });
    }

    private void doPreviewBoot() {
        String host = etHost.getText().toString().trim();
        ioExec.execute(() -> {
            try {
                MiniDashClient.previewBootAnim(connector, host, 10950);
                appendLog("已触发车机回放开机动画");
            } catch (Exception e) {
                appendLog("回放开机动画失败: " + e.getMessage());
            }
        });
    }

    private void doPushBundled(ThemePackBuilder.ThemeSummary ts) {
        String host = etHost.getText().toString().trim();
        ioExec.execute(() -> {
            try {
                appendLog("开始推送主题 " + ts.id + " -> " + host + ":10950 ...");
                String md5 = MiniDashClient.pushZtheme(connector, host, 10950, ts.id, ts.zipBytes, true, this::updateProgress);
                appendLog("推送成功! id=" + ts.id + " md5=" + md5);
            } catch (Exception e) {
                appendLog("推送主题失败: " + e.getMessage());
            }
        });
    }

    private void doSelectId(String id) {
        String host = etHost.getText().toString().trim();
        ioExec.execute(() -> {
            try {
                MiniDashClient.selectTheme(connector, host, 10950, id);
                appendLog("车机已切换主题 -> " + id);
            } catch (Exception e) {
                appendLog("切换失败: " + e.getMessage());
            }
        });
    }

    private void doBuildAndPushCustom() {
        String host = etHost.getText().toString().trim();
        String id = etCustomId.getText().toString().trim().toLowerCase(Locale.ROOT);
        String name = etCustomName.getText().toString().trim();
        String layout = String.valueOf(spLayout.getSelectedItem());
        String bootStyle = String.valueOf(spBootStyle.getSelectedItem());
        int palIdx = spPalette.getSelectedItemPosition();

        String bgTop = "#04070F", bgBot = "#0A1426", accent = "#1EE0FF", spd = "#FFFFFF";
        if (palIdx == 1) {
            bgTop = "#0B050D"; bgBot = "#180A14"; accent = "#F43F5E";
        } else if (palIdx == 2) {
            bgTop = "#040F0A"; bgBot = "#0A2016"; accent = "#39FF88";
        } else if (palIdx == 3) {
            bgTop = "#EDF3FA"; bgBot = "#DFE8F5"; accent = "#0284C7"; spd = "#0F172A";
        }

        final String fBgTop = bgTop;
        final String fBgBot = bgBot;
        final String fAccent = accent;
        final String fSpd = spd;

        ioExec.execute(() -> {
            try {
                byte[] zip = ThemePackBuilder.buildCustomZtheme(id, name, layout, bootStyle, fBgTop, fBgBot, fAccent, fSpd, null);
                String md5 = MiniDashClient.pushZtheme(connector, host, 10950, id, zip, true, this::updateProgress);
                appendLog("自定义主题 " + id + " 推送并激活成功 (" + zip.length + " B, md5=" + md5 + ")");
            } catch (Exception e) {
                appendLog("自定义主题推送失败: " + e.getMessage());
            }
        });
    }

    private void pickImage() {
        Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        i.addCategory(Intent.CATEGORY_OPENABLE);
        i.setType("image/*");
        startActivityForResult(i, REQ_PICK_IMAGE);
    }

    private void pickOtaPack() {
        Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        i.addCategory(Intent.CATEGORY_OPENABLE);
        i.setType("*/*");
        startActivityForResult(i, REQ_PICK_OTA);
    }

    private void pickZtheme() {
        Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        i.addCategory(Intent.CATEGORY_OPENABLE);
        i.setType("*/*");
        startActivityForResult(i, REQ_PICK_ZTHEME);
    }

    @Override
    protected void onActivityResult(int req, int res, Intent data) {
        super.onActivityResult(req, res, data);
        if (res != RESULT_OK || data == null || data.getData() == null) {
            return;
        }
        Uri uri = data.getData();
        String host = etHost.getText().toString().trim();
        if (req == REQ_PICK_IMAGE) {
            ioExec.execute(() -> {
                try (InputStream is = getContentResolver().openInputStream(uri)) {
                    byte[] raw = MiniDashClient.readAllBytes(is);
                    byte[] png = ThemePackBuilder.scaleToDashboardPng(raw);
                    appendLog("已缩放图片为 1024x600 PNG (" + png.length + " B)，推送壁纸中...");
                    String md5 = MiniDashClient.pushWallpaperPng(connector, host, 10950, png, this::updateProgress);
                    appendLog("壁纸推送成功! md5=" + md5);
                } catch (Exception e) {
                    appendLog("壁纸推送失败: " + e.getMessage());
                }
            });
        } else if (req == REQ_PICK_ZTHEME) {
            ioExec.execute(() -> {
                try (InputStream is = getContentResolver().openInputStream(uri)) {
                    byte[] raw = MiniDashClient.readAllBytes(is);
                    ThemePackBuilder.ThemeSummary ts = ThemePackBuilder.parseZtheme("external.ztheme", raw);
                    appendLog("读取外部主题 " + ts.id + " (" + ts.name + "), 推送中...");
                    String md5 = MiniDashClient.pushZtheme(connector, host, 10950, ts.id, raw, true, this::updateProgress);
                    appendLog("外部主题安装并激活成功! id=" + ts.id + " md5=" + md5);
                } catch (Exception e) {
                    appendLog("外部主题推送失败: " + e.getMessage());
                }
            });
        } else if (req == REQ_PICK_OTA) {
            long sz = queryUriSize(uri);
            ioExec.execute(() -> {
                try (InputStream is = getContentResolver().openInputStream(uri)) {
                    appendLog("开始推送固件 OTA (" + (sz / (1024 * 1024)) + " MB) -> " + host + ":10086 ...");
                    MiniDashClient.pushOtaPack(connector, host, 10086, is, sz, true, this::updateProgress);
                    appendLog("固件推送完成，已发送 OTA 升级指令，仪表将进入刷写阶段！");
                } catch (Exception e) {
                    appendLog("OTA 推送失败: " + e.getMessage());
                }
            });
        }
    }

    private long queryUriSize(Uri uri) {
        try (Cursor c = getContentResolver().query(uri, null, null, null, null)) {
            if (c != null && c.moveToFirst()) {
                int idx = c.getColumnIndex(OpenableColumns.SIZE);
                if (idx >= 0) {
                    long sz = c.getLong(idx);
                    if (sz > 0) {
                        return sz;
                    }
                }
            }
        } catch (Exception ignored) {
        }
        try (android.content.res.AssetFileDescriptor afd = getContentResolver().openAssetFileDescriptor(uri, "r")) {
            if (afd != null && afd.getLength() > 0) {
                return afd.getLength();
            }
        } catch (Exception ignored) {
        }
        return 0;
    }

    private void updateProgress(long sent, long total) {
        int pct = total > 0 ? (int) ((sent * 100L) / total) : 0;
        runOnUiThread(() -> {
            progressBar.setProgress(pct);
            tvProgressLabel.setText(String.format(Locale.US, "传输进度: %d%% (%.2f / %.2f MB)",
                    pct, sent / 1048576.0, Math.max(1, total) / 1048576.0));
        });
    }

    private void appendLog(String line) {
        String ts = new SimpleDateFormat("HH:mm:ss", Locale.US).format(new Date());
        runOnUiThread(() -> {
            logBuf.append("[").append(ts).append("] ").append(line).append("\n");
            tvLogs.setText(logBuf.toString());
        });
    }

    private int dp(int v) {
        return Math.round(v * getResources().getDisplayMetrics().density);
    }

    private TextView makeTitle(String txt, int sp, String hex) {
        TextView tv = new TextView(this);
        tv.setText(txt);
        tv.setTextSize(sp);
        tv.setTextColor(Color.parseColor(hex));
        tv.setPadding(0, dp(2), 0, dp(6));
        return tv;
    }

    private TextView makeLabel(String txt, String hex, int sp) {
        TextView tv = new TextView(this);
        tv.setText(txt);
        tv.setTextSize(sp);
        tv.setTextColor(Color.parseColor(hex));
        return tv;
    }

    private EditText makeInput(String init, String hint) {
        EditText et = new EditText(this);
        et.setText(init);
        et.setHint(hint);
        et.setTextColor(Color.WHITE);
        et.setHintTextColor(Color.GRAY);
        et.setBackgroundColor(Color.parseColor("#1E293B"));
        et.setPadding(dp(8), dp(6), dp(8), dp(6));
        return et;
    }

    private Button makeButton(String txt, String hex, View.OnClickListener l) {
        Button b = new Button(this);
        b.setText(txt);
        b.setTextColor(Color.WHITE);
        b.setBackgroundColor(Color.parseColor(hex));
        b.setGravity(Gravity.CENTER);
        b.setOnClickListener(l);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        lp.setMargins(dp(3), dp(4), dp(3), dp(4));
        b.setLayoutParams(lp);
        return b;
    }

    private LinearLayout makeCard() {
        LinearLayout ll = new LinearLayout(this);
        ll.setOrientation(LinearLayout.VERTICAL);
        ll.setBackgroundColor(Color.parseColor("#111927"));
        int p = dp(12);
        ll.setPadding(p, p, p, p);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        lp.topMargin = dp(10);
        ll.setLayoutParams(lp);
        return ll;
    }
}
