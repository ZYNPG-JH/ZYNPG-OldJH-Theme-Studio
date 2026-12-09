package com.zeeho.minidash.pusher;

import java.io.ByteArrayOutputStream;
import java.io.DataInputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.Socket;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.StandardCharsets;
import org.json.JSONObject;

public class MiniDashClient {
    public static final int MSG_WALLPAPER_START = 0x10000043;
    public static final int MSG_WALLPAPER_DATA = 0x10000044;
    public static final int MSG_WALLPAPER_END = 0x10000045;
    public static final int MSG_WALLPAPER_VERIFY = 0x10000046;

    public static final int MSG_THEME_LIST_REQ = 0x10000051;
    public static final int MSG_THEME_SELECT_REQ = 0x10000052;
    public static final int MSG_THEME_PUSH_START = 0x10000053;
    public static final int MSG_THEME_PUSH_DATA = 0x10000054;
    public static final int MSG_THEME_PUSH_END = 0x10000055;
    public static final int MSG_THEME_DELETE_REQ = 0x10000056;
    public static final int MSG_THEME_PREVIEW_BOOT = 0x10000058;

    public interface ProgressListener {
        void onProgress(long sent, long total);
    }

    private static void writeFrame(OutputStream os, int f0, int f1, int msgType, byte[] body) throws IOException {
        ByteBuffer hdr = ByteBuffer.allocate(10).order(ByteOrder.BIG_ENDIAN);
        hdr.put((byte) f0);
        hdr.put((byte) f1);
        hdr.putInt(msgType);
        hdr.putInt(body.length);
        os.write(hdr.array());
        if (body.length > 0) {
            os.write(body);
        }
        os.flush();
    }

    private static byte[] readFrame(InputStream is) throws IOException {
        DataInputStream dis = new DataInputStream(is);
        byte[] hdr = new byte[10];
        dis.readFully(hdr);
        ByteBuffer bb = ByteBuffer.wrap(hdr).order(ByteOrder.BIG_ENDIAN);
        bb.get();
        bb.get();
        bb.getInt();
        int len = bb.getInt();
        if (len < 0 || len > 16 * 1024 * 1024) {
            throw new IOException("Invalid frame length: " + len);
        }
        byte[] body = new byte[len];
        if (len > 0) {
            dis.readFully(body);
        }
        return body;
    }

    public static JSONObject listThemes(WifiSoftApConnector conn, String host, int port) throws Exception {
        try (Socket s = conn.openSocket(host, port, 5000)) {
            writeFrame(s.getOutputStream(), 0, 2, MSG_THEME_LIST_REQ, "{}".getBytes(StandardCharsets.UTF_8));
            byte[] resp = readFrame(s.getInputStream());
            return new JSONObject(new String(resp, StandardCharsets.UTF_8));
        }
    }

    public static void selectTheme(WifiSoftApConnector conn, String host, int port, String id) throws Exception {
        try (Socket s = conn.openSocket(host, port, 5000)) {
            byte[] body = new JSONObject().put("id", id).toString().getBytes(StandardCharsets.UTF_8);
            writeFrame(s.getOutputStream(), 0, 2, MSG_THEME_SELECT_REQ, body);
            JSONObject ack = new JSONObject(new String(readFrame(s.getInputStream()), StandardCharsets.UTF_8));
            if (ack.optInt("code", -1) != 0) {
                throw new IOException("车机切换拒绝: " + ack);
            }
        }
    }

    public static void deleteTheme(WifiSoftApConnector conn, String host, int port, String id) throws Exception {
        try (Socket s = conn.openSocket(host, port, 5000)) {
            byte[] body = new JSONObject().put("id", id).toString().getBytes(StandardCharsets.UTF_8);
            writeFrame(s.getOutputStream(), 0, 2, MSG_THEME_DELETE_REQ, body);
            JSONObject ack = new JSONObject(new String(readFrame(s.getInputStream()), StandardCharsets.UTF_8));
            if (ack.optInt("code", -1) != 0) {
                throw new IOException("车机删除拒绝: " + ack);
            }
        }
    }

    public static void resetTheme(WifiSoftApConnector conn, String host, int port) throws Exception {
        deleteTheme(conn, host, port, "active");
    }

    public static void previewBootAnim(WifiSoftApConnector conn, String host, int port) throws Exception {
        try (Socket s = conn.openSocket(host, port, 5000)) {
            writeFrame(s.getOutputStream(), 0, 2, MSG_THEME_PREVIEW_BOOT, "{}".getBytes(StandardCharsets.UTF_8));
            JSONObject ack = new JSONObject(new String(readFrame(s.getInputStream()), StandardCharsets.UTF_8));
            if (ack.optInt("code", -1) != 0) {
                throw new IOException("开机动画预览拒绝: " + ack);
            }
        }
    }

    public static String pushZtheme(
            WifiSoftApConnector conn,
            String host,
            int port,
            String id,
            byte[] zipBytes,
            boolean activate,
            ProgressListener cb) throws Exception {
        String md5 = ThemePackBuilder.md5Hex(zipBytes);
        try (Socket s = conn.openSocket(host, port, 5000)) {
            OutputStream os = s.getOutputStream();
            InputStream is = s.getInputStream();

            JSONObject start = new JSONObject()
                    .put("id", id)
                    .put("fileSize", zipBytes.length)
                    .put("md5", md5)
                    .put("activate", activate ? "true" : "false");
            writeFrame(os, 0, 2, MSG_THEME_PUSH_START, start.toString().getBytes(StandardCharsets.UTF_8));
            JSONObject startAck = new JSONObject(new String(readFrame(is), StandardCharsets.UTF_8));
            if (startAck.optInt("code", -1) != 0) {
                throw new IOException("PUSH_START 拒绝: " + startAck);
            }

            int off = 0;
            while (off < zipBytes.length) {
                int len = Math.min(32 * 1024, zipBytes.length - off);
                byte[] chunk = new byte[len];
                System.arraycopy(zipBytes, off, chunk, 0, len);
                writeFrame(os, 0, 0, MSG_THEME_PUSH_DATA, chunk);
                off += len;
                if (cb != null) {
                    cb.onProgress(off, zipBytes.length);
                }
            }

            writeFrame(os, 0, 2, MSG_THEME_PUSH_END, "{}".getBytes(StandardCharsets.UTF_8));
            JSONObject endAck = new JSONObject(new String(readFrame(is), StandardCharsets.UTF_8));
            if (endAck.optInt("code", -1) != 0) {
                throw new IOException("PUSH_END 失败: " + endAck);
            }
        }
        return md5;
    }

    public static String pushWallpaperPng(
            WifiSoftApConnector conn,
            String host,
            int port,
            byte[] pngBytes,
            ProgressListener cb) throws Exception {
        ByteArrayOutputStream zipBaos = new ByteArrayOutputStream();
        try (java.util.zip.ZipOutputStream zos = new java.util.zip.ZipOutputStream(zipBaos)) {
            zos.putNextEntry(new java.util.zip.ZipEntry("2.png"));
            zos.write(pngBytes);
            zos.closeEntry();
        }
        byte[] zipBytes = zipBaos.toByteArray();
        String md5 = ThemePackBuilder.md5Hex(zipBytes);
        try (Socket s = conn.openSocket(host, port, 5000)) {
            OutputStream os = s.getOutputStream();
            InputStream is = s.getInputStream();

            JSONObject start = new JSONObject()
                    .put("displayWallpaperSet", "2")
                    .put("fileSize", zipBytes.length)
                    .put("md5", md5);
            writeFrame(os, 0, 2, MSG_WALLPAPER_START, start.toString().getBytes(StandardCharsets.UTF_8));
            JSONObject ack = new JSONObject(new String(readFrame(is), StandardCharsets.UTF_8));
            if (ack.optInt("code", -1) != 0) {
                throw new IOException("壁纸握手失败: " + ack);
            }

            int off = 0;
            while (off < zipBytes.length) {
                int len = Math.min(32 * 1024, zipBytes.length - off);
                byte[] chunk = new byte[len];
                System.arraycopy(zipBytes, off, chunk, 0, len);
                writeFrame(os, 0, 0, MSG_WALLPAPER_DATA, chunk);
                off += len;
                if (cb != null) {
                    cb.onProgress(off, zipBytes.length);
                }
            }

            writeFrame(os, 0, 2, MSG_WALLPAPER_END, "{}".getBytes(StandardCharsets.UTF_8));
            readFrame(is); // 0x80000045 END_ACK
            readFrame(is); // 0x10000046 VERIFY
            writeFrame(os, 0, 2, 0x80000046, "{\"code\":0}".getBytes(StandardCharsets.UTF_8));
        }
        return md5;
    }

    public static void pushOtaPack(
            WifiSoftApConnector conn,
            String host,
            int otaPort,
            InputStream packStream,
            long totalSize,
            boolean triggerOta,
            ProgressListener cb) throws Exception {
        try (Socket s = conn.openSocket(host, otaPort, 8000)) {
            s.setTcpNoDelay(true);
            OutputStream os = s.getOutputStream();
            String szStr = String.valueOf(totalSize);
            if (szStr.length() == 3) {
                szStr = szStr + "\n";
            }
            os.write(szStr.getBytes(StandardCharsets.US_ASCII));
            os.flush();
            Thread.sleep(1000);

            byte[] fname = "GEMINI_PACK.BIN".getBytes(StandardCharsets.US_ASCII);
            os.write(fname);
            os.flush();
            Thread.sleep(1000);

            byte[] buf = new byte[256 * 1024];
            long sent = 0;
            int n;
            while ((n = packStream.read(buf)) != -1) {
                os.write(buf, 0, n);
                sent += n;
                if (cb != null) {
                    cb.onProgress(sent, totalSize);
                }
            }
            os.flush();
            s.shutdownOutput();
            s.setSoTimeout(2500);
            InputStream is = s.getInputStream();
            byte[] drain = new byte[256];
            try {
                while (is.read(drain) != -1) {
                    // consume until FIN or timeout
                }
            } catch (java.net.SocketTimeoutException ignored) {
                // cfmoto_P2p_server leaves client_fd open after fclose
            }
        }

        if (triggerOta) {
            Thread.sleep(1000);
            try (Socket s2 = conn.openSocket(host, otaPort, 5000)) {
                s2.setTcpNoDelay(true);
                s2.getOutputStream().write("OTA".getBytes(StandardCharsets.US_ASCII));
                s2.getOutputStream().flush();
                Thread.sleep(2000);
            }
        }
    }

    public static byte[] readAllBytes(InputStream is) throws IOException {
        ByteArrayOutputStream baos = new ByteArrayOutputStream();
        byte[] buf = new byte[16384];
        int n;
        while ((n = is.read(buf)) != -1) {
            baos.write(buf, 0, n);
        }
        return baos.toByteArray();
    }
}
