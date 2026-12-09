package com.zeeho.minidash.pusher;

import android.content.Context;
import android.net.ConnectivityManager;
import android.net.LinkAddress;
import android.net.LinkProperties;
import android.net.Network;
import android.net.NetworkCapabilities;
import android.net.NetworkRequest;
import android.net.wifi.WifiInfo;
import android.net.wifi.WifiManager;
import android.net.wifi.WifiNetworkSpecifier;
import java.io.IOException;
import java.net.Inet4Address;
import java.net.InetAddress;
import java.net.InetSocketAddress;
import java.net.Socket;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicReference;

public class WifiSoftApConnector {
    public interface LogListener {
        void onLog(String msg);
    }

    private final ConnectivityManager cm;
    private final WifiManager wm;
    private volatile Network boundNetwork;
    private ConnectivityManager.NetworkCallback activeCb;

    public WifiSoftApConnector(Context ctx) {
        Context app = ctx.getApplicationContext();
        this.cm = (ConnectivityManager) app.getSystemService(Context.CONNECTIVITY_SERVICE);
        this.wm = (WifiManager) app.getSystemService(Context.WIFI_SERVICE);
    }

    public synchronized void release() {
        if (activeCb != null && cm != null) {
            try {
                cm.unregisterNetworkCallback(activeCb);
            } catch (Exception ignored) {
            }
            activeCb = null;
        }
        boundNetwork = null;
        if (cm != null) {
            try {
                cm.bindProcessToNetwork(null);
            } catch (Exception ignored) {
            }
        }
    }

    public boolean connectBlocking(String ssid, String passphrase, int timeoutSec, LogListener log) {
        Network existing = findExistingWifiNetwork(ssid);
        if (existing != null) {
            applyNetwork(existing);
            log.onLog("复用已连接热点: " + ssid + " IP=" + getLocalIpv4(existing));
            return true;
        }

        release();
        WifiNetworkSpecifier.Builder spec = new WifiNetworkSpecifier.Builder().setSsid(ssid);
        if (passphrase != null && !passphrase.isEmpty()) {
            spec.setWpa2Passphrase(passphrase);
        }
        NetworkRequest req = new NetworkRequest.Builder()
                .addTransportType(NetworkCapabilities.TRANSPORT_WIFI)
                .removeCapability(NetworkCapabilities.NET_CAPABILITY_INTERNET)
                .setNetworkSpecifier(spec.build())
                .build();

        CountDownLatch latch = new CountDownLatch(1);
        AtomicReference<Network> result = new AtomicReference<>();

        ConnectivityManager.NetworkCallback cb = new ConnectivityManager.NetworkCallback() {
            @Override
            public void onAvailable(Network network) {
                result.set(network);
                applyNetwork(network);
                latch.countDown();
            }

            @Override
            public void onUnavailable() {
                latch.countDown();
            }

            @Override
            public void onLost(Network network) {
                if (network.equals(boundNetwork)) {
                    boundNetwork = null;
                }
            }
        };
        activeCb = cb;
        log.onLog("正在请求系统连接热点 " + ssid + " (请在弹窗确认)...");
        cm.requestNetwork(req, cb, timeoutSec * 1000);
        try {
            latch.await(timeoutSec + 2L, TimeUnit.SECONDS);
        } catch (InterruptedException ignored) {
        }
        Network net = result.get();
        if (net != null) {
            log.onLog("已绑定 SoftAP 网络: " + ssid + " localIP=" + getLocalIpv4(net));
            return true;
        }
        log.onLog("热点连接超时或被取消: " + ssid);
        return false;
    }

    private void applyNetwork(Network net) {
        boundNetwork = net;
        if (cm != null) {
            try {
                cm.bindProcessToNetwork(net);
            } catch (Exception ignored) {
            }
        }
    }

    public Socket openSocket(String host, int port, int timeoutMs) throws IOException {
        Network net = boundNetwork;
        if (net == null) {
            net = findExistingWifiNetwork(null);
        }
        Socket s = (net != null) ? net.getSocketFactory().createSocket() : new Socket();
        s.setTcpNoDelay(true);
        s.setSoTimeout(20000);
        s.connect(new InetSocketAddress(host, port), timeoutMs);
        return s;
    }

    private Network findExistingWifiNetwork(String targetSsid) {
        if (wm == null || cm == null) {
            return null;
        }
        try {
            if (targetSsid != null) {
                WifiInfo wi = wm.getConnectionInfo();
                String cur = (wi != null && wi.getSSID() != null) ? wi.getSSID().replace("\"", "") : "";
                if (!targetSsid.equals(cur)) {
                    return null;
                }
            }
            for (Network n : cm.getAllNetworks()) {
                NetworkCapabilities nc = cm.getNetworkCapabilities(n);
                if (nc != null && nc.hasTransport(NetworkCapabilities.TRANSPORT_WIFI)) {
                    if (!getLocalIpv4(n).isEmpty()) {
                        return n;
                    }
                }
            }
        } catch (Exception ignored) {
        }
        return null;
    }

    private String getLocalIpv4(Network net) {
        if (cm == null || net == null) {
            return "";
        }
        LinkProperties lp = cm.getLinkProperties(net);
        if (lp == null) {
            return "";
        }
        for (LinkAddress la : lp.getLinkAddresses()) {
            InetAddress addr = la.getAddress();
            if (addr instanceof Inet4Address && !addr.isLoopbackAddress()) {
                return addr.getHostAddress();
            }
        }
        return "";
    }
}
