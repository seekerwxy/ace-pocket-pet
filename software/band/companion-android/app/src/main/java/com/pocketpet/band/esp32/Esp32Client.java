package com.pocketpet.band.esp32;

import java.io.BufferedReader;
import java.io.InputStreamReader;
import java.net.HttpURLConnection;
import java.net.URL;
import java.net.URLEncoder;
import java.nio.charset.StandardCharsets;

/**
 * ESP32 Pocket Pet HTTP 客户端（固件 API v1）。
 * GET /api/state  → 状态 JSON
 * GET /api/action?do=... → 执行动作并回传状态 JSON
 */
public class Esp32Client {

    private String baseUrl; // 如 http://192.168.1.100/

    public Esp32Client(String baseUrl) {
        setBaseUrl(baseUrl);
    }

    public void setBaseUrl(String baseUrl) {
        if (baseUrl == null) return;
        String b = baseUrl.trim();
        if (!b.endsWith("/")) b = b + "/";
        this.baseUrl = b;
    }

    public String getBaseUrl() {
        return baseUrl;
    }

    /** GET /api/state，返回原始 JSON 字符串 */
    public String getState() throws Exception {
        return httpGet(baseUrl + "api/state");
    }

    /** GET /api/action?do=<action>，返回原始 JSON 字符串 */
    public String sendAction(String action) throws Exception {
        String q = URLEncoder.encode(action, StandardCharsets.UTF_8.name());
        return httpGet(baseUrl + "api/action?do=" + q);
    }

    private String httpGet(String urlStr) throws Exception {
        HttpURLConnection conn = (HttpURLConnection) new URL(urlStr).openConnection();
        conn.setConnectTimeout(5000);
        conn.setReadTimeout(5000);
        conn.setRequestMethod("GET");
        int code = conn.getResponseCode();
        BufferedReader reader = new BufferedReader(
                new InputStreamReader(code >= 400 ? conn.getErrorStream() : conn.getInputStream(),
                        StandardCharsets.UTF_8));
        StringBuilder sb = new StringBuilder();
        String line;
        while ((line = reader.readLine()) != null) sb.append(line);
        reader.close();
        conn.disconnect();
        if (code >= 400) {
            throw new Exception("HTTP " + code + ": " + sb);
        }
        return sb.toString();
    }
}
