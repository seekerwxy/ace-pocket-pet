package com.pocketpet.band.esp32;

import org.json.JSONObject;

/**
 * 宠物状态模型，对应固件 /api/state 的 JSON v1 契约。
 * 字段含义见 software/band/README.md「固件 API 契约 v1」。
 */
public class PetState {

    public int v;
    public int hunger;      // 0~100, 越高越饿
    public int happiness;   // 0~100
    public int energy;      // 0~100
    public boolean asleep;
    public boolean fainted;
    public boolean visible;
    public String face = "";
    public long day;
    public String balance = "---";
    public String mode = "";

    public static PetState fromJson(String json) throws Exception {
        JSONObject o = new JSONObject(json);
        PetState s = new PetState();
        s.v = o.optInt("v", 1);
        s.hunger = o.optInt("hunger", 0);
        s.happiness = o.optInt("happiness", 0);
        s.energy = o.optInt("energy", 0);
        s.asleep = o.optBoolean("asleep", false);
        s.fainted = o.optBoolean("fainted", false);
        s.visible = o.optBoolean("visible", true);
        s.face = o.optString("face", "");
        s.day = o.optLong("day", 1);
        s.balance = o.optString("balance", "---");
        s.mode = o.optString("mode", "");
        return s;
    }

    /** 人类可读的一行状态摘要（供桥接日志/界面显示） */
    public String summary() {
        return String.format("饱腹=%d 心情=%d 精力=%d 状态=%s 第%d天",
                hunger, happiness, energy,
                fainted ? "饿晕" : (asleep ? "睡觉" : (visible ? "醒着" : "隐藏")),
                day);
    }
}
