package com.pocketpet.band;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.ServiceInfo;
import android.os.Binder;
import android.os.Build;
import android.os.IBinder;

import androidx.core.app.NotificationCompat;

import com.pocketpet.band.bridge.PetMessageHandler;
import com.pocketpet.band.bridge.WearableBridge;
import com.pocketpet.band.esp32.Esp32Client;

/**
 * 前台服务：常驻持有手环桥接层，App 退到后台时仍能接收手环 interconnect 消息并转发 ESP32。
 * MainActivity 通过 bind 获取本服务实例并挂接 UI 监听。
 */
public class BridgeService extends Service {

    private static final String CHANNEL_ID = "pocketpet_bridge";
    private static final int NOTIF_ID = 1;
    private static final String PREFS = "pocketpet_prefs";
    private static final String KEY_ESP32_URL = "esp32_url";

    private static BridgeService instance;

    public WearableBridge bridge;
    public PetMessageHandler messageHandler;
    public Esp32Client esp32Client;

    private final IBinder binder = new LocalBinder();

    public static BridgeService get() {
        return instance;
    }

    public class LocalBinder extends Binder {
        public BridgeService getService() {
            return BridgeService.this;
        }
    }

    @Override
    public void onCreate() {
        super.onCreate();
        instance = this;

        String savedUrl = getSharedPreferences(PREFS, MODE_PRIVATE)
                .getString(KEY_ESP32_URL, "http://192.168.1.100/");
        esp32Client = new Esp32Client(savedUrl);
        bridge = new WearableBridge(null);
        messageHandler = new PetMessageHandler(esp32Client, bridge, null);
        bridge.initAndConnect(this);

        startForegroundCompat();
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        // START_STICKY：进程被系统回收后尝试重启
        return START_STICKY;
    }

    @Override
    public IBinder onBind(Intent intent) {
        return binder;
    }

    @Override
    public void onDestroy() {
        bridge.removeListener();
        instance = null;
        super.onDestroy();
    }

    private void startForegroundCompat() {
        NotificationChannel channel = new NotificationChannel(
                CHANNEL_ID, "PocketPet 桥接", NotificationManager.IMPORTANCE_LOW);
        NotificationManager nm = getSystemService(NotificationManager.class);
        nm.createNotificationChannel(channel);

        Intent intent = new Intent(this, MainActivity.class);
        PendingIntent pi = PendingIntent.getActivity(this, 0, intent,
                PendingIntent.FLAG_IMMUTABLE);

        Notification notification = new NotificationCompat.Builder(this, CHANNEL_ID)
                .setContentTitle("pocket pet bridge")
                .setContentText("手环桥接运行中")
                .setSmallIcon(android.R.drawable.ic_menu_compass)
                .setContentIntent(pi)
                .setOngoing(true)
                .build();

        if (Build.VERSION.SDK_INT >= 34) {
            startForeground(NOTIF_ID, notification,
                    ServiceInfo.FOREGROUND_SERVICE_TYPE_CONNECTED_DEVICE);
        } else {
            startForeground(NOTIF_ID, notification);
        }
    }
}
