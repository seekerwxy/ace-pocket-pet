package com.pocketpet.band.bridge;

import android.util.Log;

import com.google.gson.Gson;
import com.google.gson.JsonObject;
import com.google.gson.JsonParser;
import com.pocketpet.band.esp32.Esp32Client;

import java.nio.charset.StandardCharsets;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

/**
 * interconnect 消息 → ESP32 HTTP 转发器。
 * 手环 PET 消息 {cmd:get_state|action, do:...} → ESP32 /api/state 或 /api/action → 回传状态 JSON。
 * 响应统一为 {cmd:"state", ...固件状态字段} 或 {cmd:"error", msg}（见 README 消息协议 v1）。
 */
public class PetMessageHandler {

    public interface Listener {
        void onLog(String line);
    }

    private static final String TAG = "PetMsgHandler";

    private final Gson gson = new Gson();
    private final Esp32Client esp32;
    private final WearableBridge bridge;
    private Listener listener;
    private final ExecutorService pool = Executors.newSingleThreadExecutor();

    public PetMessageHandler(Esp32Client esp32, WearableBridge bridge, Listener listener) {
        this.esp32 = esp32;
        this.bridge = bridge;
        this.listener = listener;
    }

    /** 运行时切换日志监听（服务常驻，Activity 挂接/解绑） */
    public void setListener(Listener listener) {
        this.listener = listener;
    }

    /** 由 WearableBridge 回调（可在线程池外直接调用，内部自行切线程） */
    public void onMessageReceived(String nodeId, byte[] bytes) {
        pool.execute(() -> handle(nodeId, bytes));
    }

    private void handle(String nodeId, byte[] bytes) {
        try {
            String data = new String(bytes, StandardCharsets.UTF_8);
            log("收到消息: " + data);

            InterconnectStructures.PacketIn packet = gson.fromJson(data, InterconnectStructures.PacketIn.class);
            InterconnectStructures.InterconnectMessage msg =
                    gson.fromJson(packet.message, InterconnectStructures.InterconnectMessage.class);

            String responseBody;
            if ("PET".equals(msg.msgtype)) {
                responseBody = handlePet(msg.message);
            } else if ("HELLO".equals(msg.msgtype)) {
                responseBody = "{\"content\":\"OK\"}";
            } else {
                responseBody = errorJson("未知 msgtype: " + msg.msgtype);
            }

            InterconnectStructures.PacketOut out = new InterconnectStructures.PacketOut();
            out.id = packet.id;
            out.response = responseBody;
            bridge.sendMessage(nodeId, gson.toJson(out).getBytes(StandardCharsets.UTF_8));
            log("回送消息: " + gson.toJson(out));
        } catch (Exception e) {
            log("消息处理异常: " + e);
        }
    }

    private String handlePet(String payload) {
        try {
            InterconnectStructures.PetRequest req = gson.fromJson(payload, InterconnectStructures.PetRequest.class);
            String json;
            if ("get_state".equals(req.cmd)) {
                json = esp32.getState();
            } else if ("action".equals(req.cmd)) {
                json = esp32.sendAction(req.do_);
            } else {
                return errorJson("未知 PET cmd: " + (req == null ? "null" : req.cmd));
            }
            // 固件返回状态 JSON，包装为 {cmd:"state", ...} 回传手环
            JsonObject obj = JsonParser.parseString(json).getAsJsonObject();
            obj.addProperty("cmd", "state");
            return obj.toString();
        } catch (Exception e) {
            log("ESP32 请求失败: " + e);
            return errorJson("ESP32 请求失败: " + e.getMessage());
        }
    }

    private String errorJson(String msg) {
        JsonObject o = new JsonObject();
        o.addProperty("cmd", "error");
        o.addProperty("msg", msg);
        return o.toString();
    }

    private void log(String line) {
        Log.d(TAG, line);
        if (listener != null) listener.onLog(line);
    }
}
