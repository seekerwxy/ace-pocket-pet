package com.pocketpet.band.bridge;

import java.util.List;
import java.util.Map;

/**
 * interconnect 消息结构。
 * 信封格式对齐社区验证过的实现（HyperbiliInterconnect）：
 *   字节流 = {id, message}，message 是字符串化的 {msgtype, message}。
 */
public class InterconnectStructures {

    /** 手环 → App 信封 */
    public static class PacketIn {
        public String id;
        public String message; // 字符串化的 InterconnectMessage
    }

    /** App → 手环 信封 */
    public static class PacketOut {
        public String id;
        public String response; // 字符串化的响应载荷
    }

    /** 消息体 */
    public static class InterconnectMessage {
        public String msgtype; // "PET" | "HELLO" | ...
        public String message; // 字符串化的载荷
    }

    /** PET 载荷（手环 → App）：{cmd:"get_state"} 或 {cmd:"action", do:"feed"} */
    public static class PetRequest {
        public String cmd;   // get_state | action
        @com.google.gson.annotations.SerializedName("do")
        public String do_;   // action 参数（feed/pet/play/sleep/wake/mode/hide/summon）
    }

    /** PET 响应（App → 手环）：{cmd:"state", ...} 或 {cmd:"error", msg} */
    public static class PetResponse {
        public String cmd; // state | error
        // state 载荷（镜像固件 /api/state）
        public int v;
        public int hunger;
        public int happiness;
        public int energy;
        public boolean asleep;
        public boolean fainted;
        public boolean visible;
        public String face;
        public long day;
        public String balance;
        // error 载荷
        public String msg;
    }
}
