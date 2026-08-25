package com.pocketpet.band;

import android.Manifest;
import android.app.Activity;
import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.ServiceConnection;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;
import android.text.TextUtils;
import android.widget.Button;
import android.widget.EditText;
import android.widget.TextView;

import com.pocketpet.band.bridge.PetMessageHandler;
import com.pocketpet.band.bridge.WearableBridge;
import com.pocketpet.band.esp32.Esp32Client;
import com.pocketpet.band.esp32.PetState;

import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

/**
 * PocketPet Bridge 主界面。
 * 桥接层由前台服务 BridgeService 常驻持有（后台仍能收手环消息）；
 * 本界面 bind 服务并挂接 UI 监听，同时保留 ESP32 直连调试台。
 */
public class MainActivity extends Activity {

    private static final String PREFS = "pocketpet_prefs";
    private static final String KEY_ESP32_URL = "esp32_url";

    private EditText etIp;
    private TextView tvStatus;
    private TextView tvLog;
    private TextView tvBand;
    private final ExecutorService pool = Executors.newSingleThreadExecutor();
    private final Handler ui = new Handler(Looper.getMainLooper());

    private BridgeService service;
    private boolean bound = false;

    private final ServiceConnection conn = new ServiceConnection() {
        @Override
        public void onServiceConnected(ComponentName name, IBinder binder) {
            service = ((BridgeService.LocalBinder) binder).getService();
            bound = true;
            // 挂接 UI 监听（服务本体在后台运行，不依赖界面）
            service.bridge.setListener(uiListener);
            service.messageHandler.setListener(line -> appendLog(line));
            String url = service.esp32Client.getBaseUrl();
            etIp.setText(url);
            tvBand.setText("手环: 服务已连接");
            service.bridge.refreshNodes();
        }

        @Override
        public void onServiceDisconnected(ComponentName name) {
            bound = false;
            service = null;
        }
    };

    private final WearableBridge.Listener uiListener = new WearableBridge.Listener() {
        @Override
        public void onLog(String line) {
            appendLog(line);
        }

        @Override
        public void onConnected(String nodeId, String deviceName) {
            ui.post(() -> tvBand.setText("手环: " + deviceName));
        }

        @Override
        public void onDisconnected() {
            ui.post(() -> tvBand.setText("手环: 未连接"));
        }

        @Override
        public void onMessageReceived(String nodeId, byte[] bytes) {
            if (service != null) service.messageHandler.onMessageReceived(nodeId, bytes);
        }
    };

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        setContentView(R.layout.activity_main);

        etIp = findViewById(R.id.et_ip);
        tvStatus = findViewById(R.id.tv_status);
        tvLog = findViewById(R.id.tv_log);
        tvBand = findViewById(R.id.tv_band);

        findViewById(R.id.btn_refresh).setOnClickListener(v -> runApi(null));
        findViewById(R.id.btn_feed).setOnClickListener(v -> runApi("feed"));
        findViewById(R.id.btn_play).setOnClickListener(v -> runApi("play"));
        findViewById(R.id.btn_pet).setOnClickListener(v -> runApi("pet"));
        findViewById(R.id.btn_sleep).setOnClickListener(v -> runApi("sleep"));
        findViewById(R.id.btn_mode).setOnClickListener(v -> runApi("mode"));
        findViewById(R.id.btn_reconnect).setOnClickListener(v -> {
            if (service != null) service.bridge.refreshNodes();
        });

        // 启动并绑定前台服务（桥接层常驻）
        startService(new Intent(this, BridgeService.class));
        bindService(new Intent(this, BridgeService.class), conn, Context.BIND_AUTO_CREATE);

        requestBlePermissions();
    }

    @Override
    protected void onDestroy() {
        if (bound) {
            // 解绑但服务继续运行（START_STICKY）
            if (service != null) service.bridge.setListener(null);
            unbindService(conn);
            bound = false;
        }
        pool.shutdown();
        super.onDestroy();
    }

    /** ESP32 直连调试（独立于手环，验证 手机→WiFi→ESP32 腿） */
    private void runApi(String action) {
        if (service == null) {
            tvStatus.setText("服务未就绪");
            return;
        }
        Esp32Client client = service.esp32Client;
        String ip = etIp.getText().toString().trim();
        if (!TextUtils.isEmpty(ip)) {
            client.setBaseUrl(ip);
            getSharedPreferences(PREFS, MODE_PRIVATE).edit()
                    .putString(KEY_ESP32_URL, ip).apply();
        }
        setButtonsEnabled(false);
        tvStatus.setText(action == null ? "请求 /api/state ..." : "执行 " + action + " ...");
        pool.execute(() -> {
            try {
                final String json = action == null ? client.getState() : client.sendAction(action);
                final PetState st = PetState.fromJson(json);
                ui.post(() -> {
                    tvStatus.setText(st.summary());
                    appendLog((action == null ? "[state] " : "[" + action + "] ") + json);
                    setButtonsEnabled(true);
                });
            } catch (final Exception e) {
                ui.post(() -> {
                    tvStatus.setText("请求失败: " + e.getMessage());
                    appendLog("[err] " + e);
                    setButtonsEnabled(true);
                });
            }
        });
    }

    private void appendLog(String line) {
        ui.post(() -> {
            String cur = tvLog.getText().toString();
            tvLog.setText(line + "\n" + cur);
        });
    }

    private void setButtonsEnabled(boolean enabled) {
        for (int id : new int[]{R.id.btn_refresh, R.id.btn_feed, R.id.btn_play,
                R.id.btn_pet, R.id.btn_sleep, R.id.btn_mode}) {
            ((Button) findViewById(id)).setEnabled(enabled);
        }
    }

    /** BLE 运行时权限（Android 12+ 需要 SCAN/CONNECT，旧版需要定位权限） */
    private void requestBlePermissions() {
        List<String> need = new ArrayList<>();
        if (Build.VERSION.SDK_INT >= 31) {
            if (checkSelfPermission(Manifest.permission.BLUETOOTH_SCAN) != PackageManager.PERMISSION_GRANTED)
                need.add(Manifest.permission.BLUETOOTH_SCAN);
            if (checkSelfPermission(Manifest.permission.BLUETOOTH_CONNECT) != PackageManager.PERMISSION_GRANTED)
                need.add(Manifest.permission.BLUETOOTH_CONNECT);
        } else {
            if (checkSelfPermission(Manifest.permission.ACCESS_FINE_LOCATION) != PackageManager.PERMISSION_GRANTED)
                need.add(Manifest.permission.ACCESS_FINE_LOCATION);
        }
        if (!need.isEmpty()) {
            requestPermissions(need.toArray(new String[0]), 100);
        }
    }
}
