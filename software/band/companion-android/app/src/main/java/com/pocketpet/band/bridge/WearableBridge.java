package com.pocketpet.band.bridge;

import android.content.Context;
import android.util.Log;

import androidx.annotation.NonNull;

import com.xiaomi.xms.wearable.Wearable;
import com.xiaomi.xms.wearable.auth.AuthApi;
import com.xiaomi.xms.wearable.auth.Permission;
import com.xiaomi.xms.wearable.message.MessageApi;
import com.xiaomi.xms.wearable.message.OnMessageReceivedListener;
import com.xiaomi.xms.wearable.node.Node;
import com.xiaomi.xms.wearable.node.NodeApi;
import com.xiaomi.xms.wearable.tasks.OnFailureListener;
import com.xiaomi.xms.wearable.tasks.OnSuccessListener;

import java.util.List;

/**
 * 小米可穿戴 SDK 桥接层（interconnect 通道）。
 * 流程：getConnectedNodes → checkPermission(DEVICE_MANAGER) →
 *       requestPermission(DEVICE_MANAGER, NOTIFY) → addListener → 收发消息。
 * 参考实现：HyperbiliInterconnect（Searchstars），通道协议一致。
 */
public class WearableBridge {

    public interface Listener {
        void onLog(String line);

        void onConnected(String nodeId, String deviceName);

        void onDisconnected();

        void onMessageReceived(String nodeId, byte[] bytes);
    }

    private static final String TAG = "PocketPetBridge";

    private NodeApi nodeApi;
    private AuthApi authApi;
    private MessageApi messageApi;
    private Listener listener;
    private String connectedNodeId = "";
    private boolean listening = false;

    public WearableBridge(Listener listener) {
        this.listener = listener;
    }

    /** 运行时切换监听器（前台服务常驻，Activity 绑定时挂接/解绑 UI 监听） */
    public void setListener(Listener listener) {
        this.listener = listener;
    }

    /** 在 onResume/启动时调用：初始化 SDK 并尝试连接手环 */
    public void initAndConnect(Context context) {
        try {
            nodeApi = Wearable.getNodeApi(context.getApplicationContext());
            authApi = Wearable.getAuthApi(context.getApplicationContext());
            messageApi = Wearable.getMessageApi(context.getApplicationContext());
            log("SDK 初始化完成，查找已连接设备...");
            refreshNodes();
        } catch (Exception e) {
            log("SDK 初始化失败: " + e);
        }
    }

    /** 重新查询已连接节点（手环连接/断开后调用） */
    public void refreshNodes() {
        if (nodeApi == null) return;
        nodeApi.getConnectedNodes().addOnSuccessListener(new OnSuccessListener<List<Node>>() {
            @Override
            public void onSuccess(List<Node> nodes) {
                log("已连接设备数: " + (nodes == null ? 0 : nodes.size()));
                if (nodes != null && !nodes.isEmpty()) {
                    connectToNode(nodes.get(0));
                } else {
                    connectedNodeId = "";
                    if (listener != null) listener.onDisconnected();
                    log("未发现已连接的手环（请先在小米运动健康/桥接 App 中连接手环）");
                }
            }
        }).addOnFailureListener(new OnFailureListener() {
            @Override
            public void onFailure(@NonNull Exception e) {
                log("查询设备失败: " + e);
            }
        });
    }

    private void connectToNode(final Node node) {
        connectedNodeId = node.id;
        if (listener != null) listener.onConnected(node.id, node.name);
        log("设备: " + node.name + " (" + node.id + ")");

        authApi.checkPermission(node.id, Permission.DEVICE_MANAGER).addOnSuccessListener(new OnSuccessListener<Boolean>() {
            @Override
            public void onSuccess(Boolean granted) {
                log("DEVICE_MANAGER 权限当前状态: " + granted);
                requestDevicePermission(node.id);
            }
        }).addOnFailureListener(new OnFailureListener() {
            @Override
            public void onFailure(@NonNull Exception e) {
                log("检查设备权限失败: " + e + "，尝试直接申请");
                requestDevicePermission(node.id);
            }
        });
    }

    private void requestDevicePermission(String nodeId) {
        authApi.requestPermission(nodeId, Permission.DEVICE_MANAGER, Permission.NOTIFY)
                .addOnSuccessListener(new OnSuccessListener<Permission[]>() {
                    @Override
                    public void onSuccess(Permission[] permissions) {
                        log("设备权限申请成功，开始监听消息");
                        startListening(nodeId);
                    }
                }).addOnFailureListener(new OnFailureListener() {
                    @Override
                    public void onFailure(@NonNull Exception e) {
                        log("设备权限申请失败: " + e + "（手环端可能弹窗，请在手环上确认授权）");
                    }
                });
    }

    private void startListening(String nodeId) {
        if (listening) {
            log("已在监听消息，跳过重复注册");
            return;
        }
        messageApi.addListener(nodeId, new OnMessageReceivedListener() {
            @Override
            public void onMessageReceived(@NonNull String nid, @NonNull byte[] bytes) {
                if (listener != null) listener.onMessageReceived(nid, bytes);
            }
        }).addOnSuccessListener(new OnSuccessListener<Void>() {
            @Override
            public void onSuccess(Void unused) {
                listening = true;
                log("开始监听手环消息 ✅");
            }
        }).addOnFailureListener(new OnFailureListener() {
            @Override
            public void onFailure(@NonNull Exception e) {
                log("监听消息失败: " + e);
            }
        });
    }

    /** 发送消息到手环（bytes 为 JSON 信封字节） */
    public void sendMessage(String nodeId, byte[] bytes) {
        if (messageApi == null || nodeId == null || nodeId.isEmpty()) {
            log("发送失败: 未连接手环");
            return;
        }
        try {
            messageApi.sendMessage(nodeId, bytes);
        } catch (Exception e) {
            log("发送异常: " + e);
        }
    }

    public String getConnectedNodeId() {
        return connectedNodeId;
    }

    public void removeListener() {
        if (messageApi != null && !connectedNodeId.isEmpty()) {
            try {
                messageApi.removeListener(connectedNodeId);
            } catch (Exception ignored) {
            }
        }
    }

    private void log(String line) {
        Log.d(TAG, line);
        if (listener != null) listener.onLog(line);
    }
}
