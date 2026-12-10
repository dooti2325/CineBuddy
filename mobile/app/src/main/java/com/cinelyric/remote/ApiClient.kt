package com.cinelyric.remote

import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import org.json.JSONObject
import java.io.BufferedReader
import java.io.OutputStreamWriter
import java.net.HttpURLConnection
import java.net.URL

data class ServerStatus(
    val reachable: Boolean = false,
    val authenticated: Boolean = false,
    val wsClients: Int = 0,
    val trackTitle: String = "Not Playing",
    val trackArtist: String = "Start Spotify playback",
    val isPlaying: Boolean = false,
    val currentLyric: String = "---",
    val mode: String = "lyrics",
    val clockFace: String = "modern",
    val translateTo: String = "en",
    val showLyrics: Boolean = true
)

data class ActionResult(
    val ok: Boolean,
    val message: String,
    val mode: String? = null,
    val clockFace: String? = null,
    val translateTo: String? = null,
    val showLyrics: Boolean? = null
)

data class WifiNetwork(
    val ssid: String,
    val rssi: Int
)

data class EspScanResult(
    val ok: Boolean,
    val networks: List<WifiNetwork> = emptyList(),
    val currentSsid: String = "",
    val currentHost: String = "cinelyrics.onrender.com",
    val currentPort: Int = 443,
    val error: String = ""
)

object ApiClient {

    private fun cleanUrl(baseUrl: String): String {
        return baseUrl.trim().trimEnd('/')
    }

    suspend fun fetchStatus(baseUrl: String): ServerStatus = withContext(Dispatchers.IO) {
        val urlStr = "${cleanUrl(baseUrl)}/api/status"
        try {
            val conn = (URL(urlStr).openConnection() as HttpURLConnection).apply {
                requestMethod = "GET"
                connectTimeout = 2500
                readTimeout = 2500
            }
            val code = conn.responseCode
            val body = conn.inputStream.bufferedReader().use(BufferedReader::readText)
            conn.disconnect()
            if (code !in 200..299) {
                return@withContext ServerStatus(reachable = false)
            }
            val json = JSONObject(body)
            val track = json.optJSONObject("track")
            val device = json.optJSONObject("device")
            val auth = json.optBoolean("authenticated", false)

            ServerStatus(
                reachable = true,
                authenticated = auth,
                wsClients = json.optInt("ws_clients", 0),
                trackTitle = track?.optString("name", "Not Playing") ?: "Not Playing",
                trackArtist = track?.optString("artist", "")
                    ?: if (auth) "Start playback on Spotify" else "Connect Spotify on server",
                isPlaying = track?.optBoolean("is_playing", false) ?: false,
                currentLyric = json.optString("current_lyric", "").ifBlank { "---" },
                mode = device?.optString("mode", "lyrics") ?: "lyrics",
                clockFace = device?.optString("clock_face", "modern") ?: "modern",
                translateTo = device?.optString("translate_to", "en") ?: "en",
                showLyrics = device?.optBoolean("show_lyrics", true) ?: true
            )
        } catch (_: Exception) {
            ServerStatus(reachable = false)
        }
    }

    suspend fun sendControl(
        baseUrl: String,
        mode: String? = null,
        clockFace: String? = null,
        clockFormat: String? = null,
        animation: String? = null,
        translateTo: String? = null,
        showLyrics: Boolean? = null
    ): ActionResult = withContext(Dispatchers.IO) {
        val urlStr = "${cleanUrl(baseUrl)}/api/device/control"
        try {
            val payload = JSONObject().apply {
                if (mode != null) put("mode", mode)
                if (clockFace != null) put("clock_face", clockFace)
                if (clockFormat != null) put("clock_format", clockFormat)
                if (animation != null) put("animation", animation)
                if (translateTo != null) put("translate_to", translateTo)
                if (showLyrics != null) put("show_lyrics", showLyrics)
            }
            val conn = (URL(urlStr).openConnection() as HttpURLConnection).apply {
                requestMethod = "POST"
                doOutput = true
                connectTimeout = 3000
                readTimeout = 3000
                setRequestProperty("Content-Type", "application/json")
            }
            OutputStreamWriter(conn.outputStream).use { it.write(payload.toString()) }
            val code = conn.responseCode
            val stream = if (code in 200..299) conn.inputStream else conn.errorStream
            val body = stream?.bufferedReader()?.use(BufferedReader::readText).orEmpty()
            conn.disconnect()
            if (code in 200..299) {
                val device = JSONObject(body).optJSONObject("device")
                ActionResult(
                    ok = true,
                    message = "Updated",
                    mode = device?.optString("mode"),
                    clockFace = device?.optString("clock_face"),
                    translateTo = device?.optString("translate_to"),
                    showLyrics = if (device?.has("show_lyrics") == true) device.optBoolean("show_lyrics", true) else null
                )
            } else {
                ActionResult(ok = false, message = "HTTP $code")
            }
        } catch (e: Exception) {
            ActionResult(ok = false, message = e.message ?: "Connection failed")
        }
    }

    suspend fun sendMedia(baseUrl: String, action: String): ActionResult = withContext(Dispatchers.IO) {
        val urlStr = "${cleanUrl(baseUrl)}/api/media/$action"
        try {
            val conn = (URL(urlStr).openConnection() as HttpURLConnection).apply {
                requestMethod = "POST"
                doOutput = true
                connectTimeout = 3000
                readTimeout = 3000
            }
            val code = conn.responseCode
            val stream = if (code in 200..299) conn.inputStream else conn.errorStream
            val body = stream?.bufferedReader()?.use(BufferedReader::readText).orEmpty()
            conn.disconnect()
            val json = runCatching { JSONObject(body) }.getOrNull()
            val msg = json?.optString("message").orEmpty()
                .ifBlank { json?.optString("detail").orEmpty() }
                .ifBlank { if (code in 200..299) action else "HTTP $code" }
            ActionResult(ok = code in 200..299, message = msg)
        } catch (e: Exception) {
            ActionResult(ok = false, message = e.message ?: "Connection failed")
        }
    }

    suspend fun scanEspWifi(): EspScanResult = withContext(Dispatchers.IO) {
        try {
            val conn = (URL("http://192.168.4.1/api/scan").openConnection() as HttpURLConnection).apply {
                requestMethod = "GET"
                connectTimeout = 5000
                readTimeout = 8000
            }
            val code = conn.responseCode
            val body = conn.inputStream.bufferedReader().use(BufferedReader::readText)
            conn.disconnect()
            if (code !in 200..299) {
                return@withContext EspScanResult(ok = false, error = "HTTP $code")
            }
            val json = JSONObject(body)
            val arr = json.optJSONArray("networks")
            val list = mutableListOf<WifiNetwork>()
            if (arr != null) {
                for (i in 0 until arr.length()) {
                    val obj = arr.getJSONObject(i)
                    list.add(WifiNetwork(obj.optString("ssid"), obj.optInt("rssi", -99)))
                }
            }
            val cur = json.optJSONObject("current")
            EspScanResult(
                ok = true,
                networks = list.distinctBy { it.ssid }.sortedByDescending { it.rssi },
                currentSsid = cur?.optString("ssid", "") ?: "",
                currentHost = cur?.optString("wsHost", "cinelyrics.onrender.com") ?: "cinelyrics.onrender.com",
                currentPort = cur?.optInt("wsPort", 443) ?: 443
            )
        } catch (e: Exception) {
            EspScanResult(ok = false, error = "Connect to 'CineLyric-Setup' Wi-Fi first (${e.message})")
        }
    }

    suspend fun saveEspWifi(ssid: String, pass: String, wsHost: String, wsPort: Int): ActionResult =
        withContext(Dispatchers.IO) {
            try {
                val payload = JSONObject().apply {
                    put("ssid", ssid)
                    put("pass", pass)
                    put("wsHost", wsHost)
                    put("wsPort", wsPort)
                }
                val conn = (URL("http://192.168.4.1/api/save").openConnection() as HttpURLConnection).apply {
                    requestMethod = "POST"
                    doOutput = true
                    connectTimeout = 4000
                    readTimeout = 4000
                    setRequestProperty("Content-Type", "application/json")
                }
                OutputStreamWriter(conn.outputStream).use { it.write(payload.toString()) }
                val code = conn.responseCode
                conn.disconnect()
                if (code in 200..299) {
                    ActionResult(ok = true, message = "Saved! ESP8266 is rebooting...")
                } else {
                    ActionResult(ok = false, message = "Save failed (HTTP $code)")
                }
            } catch (e: Exception) {
                ActionResult(ok = false, message = e.message ?: "Connection failed")
            }
        }
}
