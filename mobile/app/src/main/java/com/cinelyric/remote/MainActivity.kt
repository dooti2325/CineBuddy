package com.cinelyric.remote

import android.content.Context
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.compose.animation.animateColorAsState
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.PlayArrow
import androidx.compose.material.icons.rounded.Settings
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.painter.Painter
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch

private val BgDark = Color(0xFF090C14)
private val CardDark = Color(0xFF131929)
private val CardInner = Color(0xFF0C111E)
private val BorderDark = Color(0xFF222D47)
private val SkyAccent = Color(0xFF38BDF8)
private val IndigoAccent = Color(0xFF818CF8)
private val SpotifyGreen = Color(0xFF1DB954)
private val TextPrimary = Color(0xFFF8FAFC)
private val TextMuted = Color(0xFF94A3B8)

class MainActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContent {
            MaterialTheme(
                colorScheme = darkColorScheme(
                    background = BgDark,
                    surface = CardDark,
                    primary = SpotifyGreen,
                    secondary = SkyAccent,
                    onBackground = TextPrimary,
                    onSurface = TextPrimary
                )
            ) {
                CineLyricRemoteApp()
            }
        }
    }
}

@OptIn(ExperimentalMaterial3Api::class)
@Composable
fun CineLyricRemoteApp() {
    val context = LocalContext.current
    val prefs = remember { context.getSharedPreferences("cinelyric_prefs", Context.MODE_PRIVATE) }
    var serverUrl by remember {
        mutableStateOf(
            prefs.getString("server_url", "https://cinelyrics.onrender.com")
                ?: "https://cinelyrics.onrender.com"
        )
    }
    var status by remember { mutableStateOf(ServerStatus()) }
    var showSettings by remember { mutableStateOf(false) }
    var showWifiSetup by remember { mutableStateOf(false) }
    val snackbarHostState = remember { SnackbarHostState() }
    val scope = rememberCoroutineScope()

    LaunchedEffect(serverUrl) {
        while (true) {
            status = ApiClient.fetchStatus(serverUrl)
            delay(2000)
        }
    }

    fun runControl(
        mode: String? = null,
        clockFace: String? = null,
        clockFormat: String? = null,
        animation: String? = null,
        translateTo: String? = null
    ) {
        scope.launch {
            val res = ApiClient.sendControl(serverUrl, mode, clockFace, clockFormat, animation, translateTo)
            if (res.ok) {
                status = status.copy(
                    mode = res.mode ?: status.mode,
                    clockFace = res.clockFace ?: status.clockFace,
                    translateTo = res.translateTo ?: status.translateTo
                )
            } else {
                snackbarHostState.showSnackbar(res.message)
            }
        }
    }

    fun runMedia(action: String) {
        scope.launch {
            val res = ApiClient.sendMedia(serverUrl, action)
            snackbarHostState.showSnackbar(res.message)
            status = ApiClient.fetchStatus(serverUrl)
        }
    }

    Scaffold(
        containerColor = BgDark,
        snackbarHost = { SnackbarHost(snackbarHostState) },
        topBar = {
            TopAppBar(
                colors = TopAppBarDefaults.topAppBarColors(containerColor = BgDark),
                title = {
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        Text(
                            "CineLyric",
                            fontWeight = FontWeight.ExtraBold,
                            color = TextPrimary,
                            fontSize = 22.sp,
                            letterSpacing = (-0.5).sp
                        )
                        Spacer(Modifier.width(10.dp))
                        StatusBadge(status)
                    }
                },
                actions = {
                    IconButton(onClick = { showWifiSetup = true }) {
                        Icon(
                            painter = painterResource(R.drawable.ic_wifi),
                            contentDescription = "Configure ESP Wi-Fi",
                            tint = SkyAccent
                        )
                    }
                    IconButton(onClick = { showSettings = true }) {
                        Icon(
                            Icons.Rounded.Settings,
                            contentDescription = "Server Settings",
                            tint = TextMuted
                        )
                    }
                }
            )
        }
    ) { padding ->
        Column(
            modifier = Modifier
                .padding(padding)
                .fillMaxSize()
                .verticalScroll(rememberScrollState())
                .padding(horizontal = 16.dp, vertical = 8.dp),
            verticalArrangement = Arrangement.spacedBy(14.dp)
        ) {
            NowPlayingCard(status)

            SectionCard(title = "DISPLAY MODE") {
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.spacedBy(10.dp)
                ) {
                    ModeTile(
                        label = "Lyrics",
                        painter = painterResource(R.drawable.ic_music),
                        selected = status.mode == "lyrics",
                        modifier = Modifier.weight(1f),
                        onClick = { runControl(mode = "lyrics") }
                    )
                    ModeTile(
                        label = "Clock",
                        painter = painterResource(R.drawable.ic_clock),
                        selected = status.mode == "clock",
                        modifier = Modifier.weight(1f),
                        onClick = { runControl(mode = "clock") }
                    )
                }
            }

            SectionCard(title = "CLOCK FACES & LYRICS") {
                Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        horizontalArrangement = Arrangement.spacedBy(10.dp)
                    ) {
                        ClockFaceTile(
                            label = "Modern",
                            selected = status.clockFace == "modern",
                            modifier = Modifier.weight(1f),
                            onClick = { runControl(clockFace = "modern") }
                        )
                        ClockFaceTile(
                            label = "Analog",
                            selected = status.clockFace == "analog",
                            modifier = Modifier.weight(1f),
                            onClick = { runControl(clockFace = "analog") }
                        )
                    }
                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        horizontalArrangement = Arrangement.spacedBy(10.dp)
                    ) {
                        ClockFaceTile(
                            label = "Matrix",
                            selected = status.clockFace == "matrix",
                            modifier = Modifier.weight(1f),
                            onClick = { runControl(clockFace = "matrix") }
                        )
                        ClockFaceTile(
                            label = "Binary",
                            selected = status.clockFace == "binary",
                            modifier = Modifier.weight(1f),
                            onClick = { runControl(clockFace = "binary") }
                        )
                    }
                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        horizontalArrangement = Arrangement.spacedBy(10.dp)
                    ) {
                        OutlinedButton(
                            onClick = { runControl(clockFormat = "toggle") },
                            modifier = Modifier.weight(1f).height(44.dp),
                            shape = RoundedCornerShape(12.dp),
                            border = BorderStroke(1.dp, BorderDark)
                        ) {
                            Text("12H / 24H", color = TextPrimary, fontWeight = FontWeight.Medium)
                        }
                        OutlinedButton(
                            onClick = { runControl(animation = "next") },
                            modifier = Modifier.weight(1f).height(44.dp),
                            shape = RoundedCornerShape(12.dp),
                            border = BorderStroke(1.dp, BorderDark)
                        ) {
                            Text("Next Anim", color = SkyAccent, fontWeight = FontWeight.Medium)
                        }
                    }

                    Spacer(Modifier.height(2.dp))
                    Text(
                        "LYRIC TRANSLATION",
                        fontSize = 10.sp,
                        fontWeight = FontWeight.SemiBold,
                        color = TextMuted,
                        letterSpacing = 1.sp
                    )
                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        horizontalArrangement = Arrangement.spacedBy(6.dp)
                    ) {
                        listOf("off" to "Off", "en" to "EN", "es" to "ES", "fr" to "FR", "de" to "DE").forEach { (code, label) ->
                            val selected = status.translateTo == code
                            val bg by animateColorAsState(if (selected) Color(0x2E38BDF8) else CardInner, label = "langBg")
                            val border by animateColorAsState(if (selected) SkyAccent else BorderDark, label = "langBorder")
                            Surface(
                                onClick = { runControl(translateTo = code) },
                                modifier = Modifier.weight(1f).height(38.dp),
                                shape = RoundedCornerShape(10.dp),
                                color = bg,
                                border = BorderStroke(1.dp, border)
                            ) {
                                Box(contentAlignment = Alignment.Center) {
                                    Text(
                                        label,
                                        color = if (selected) SkyAccent else TextPrimary,
                                        fontSize = 12.sp,
                                        fontWeight = FontWeight.SemiBold
                                    )
                                }
                            }
                        }
                    }
                }
            }

            SectionCard(title = "SPOTIFY PLAYBACK") {
                Row(
                    modifier = Modifier.fillMaxWidth().padding(vertical = 4.dp),
                    horizontalArrangement = Arrangement.SpaceEvenly,
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    FilledTonalIconButton(
                        onClick = { runMedia("previous") },
                        modifier = Modifier.size(54.dp),
                        colors = IconButtonDefaults.filledTonalIconButtonColors(containerColor = CardInner)
                    ) {
                        Icon(painterResource(R.drawable.ic_prev), "Previous", Modifier.size(26.dp), tint = TextPrimary)
                    }

                    Box(
                        modifier = Modifier
                            .size(76.dp)
                            .clip(CircleShape)
                            .background(Color(0x261DB954)),
                        contentAlignment = Alignment.Center
                    ) {
                        Button(
                            onClick = { runMedia("toggle") },
                            modifier = Modifier.size(64.dp),
                            shape = CircleShape,
                            contentPadding = PaddingValues(0.dp),
                            colors = ButtonDefaults.buttonColors(containerColor = SpotifyGreen)
                        ) {
                            if (status.isPlaying) {
                                Icon(
                                    painter = painterResource(R.drawable.ic_pause),
                                    contentDescription = "Pause",
                                    modifier = Modifier.size(30.dp),
                                    tint = Color.White
                                )
                            } else {
                                Icon(
                                    imageVector = Icons.Rounded.PlayArrow,
                                    contentDescription = "Play",
                                    modifier = Modifier.size(34.dp),
                                    tint = Color.White
                                )
                            }
                        }
                    }

                    FilledTonalIconButton(
                        onClick = { runMedia("next") },
                        modifier = Modifier.size(54.dp),
                        colors = IconButtonDefaults.filledTonalIconButtonColors(containerColor = CardInner)
                    ) {
                        Icon(painterResource(R.drawable.ic_next), "Next", Modifier.size(26.dp), tint = TextPrimary)
                    }
                }
            }

            Spacer(Modifier.height(12.dp))
        }
    }

    if (showSettings) {
        ServerSettingsDialog(
            currentUrl = serverUrl,
            onDismiss = { showSettings = false },
            onSave = { newUrl ->
                serverUrl = newUrl.trim().trimEnd('/')
                prefs.edit().putString("server_url", serverUrl).apply()
                showSettings = false
                scope.launch { status = ApiClient.fetchStatus(serverUrl) }
            }
        )
    }

    if (showWifiSetup) {
        EspWifiSetupDialog(
            onDismiss = { showWifiSetup = false },
            onDone = { msg ->
                showWifiSetup = false
                scope.launch { snackbarHostState.showSnackbar(msg) }
            }
        )
    }
}

@Composable
private fun StatusBadge(status: ServerStatus) {
    val (label, bg, fg) = when {
        !status.reachable -> Triple("Server Offline", Color(0x29EF4444), Color(0xFFF87171))
        status.wsClients > 0 -> Triple("OLED Online", Color(0x291DB954), Color(0xFF34D399))
        else -> Triple("OLED Offline", Color(0x29F59E0B), Color(0xFFFBBF24))
    }
    Row(
        modifier = Modifier
            .clip(RoundedCornerShape(999.dp))
            .background(bg)
            .padding(horizontal = 10.dp, vertical = 4.dp),
        verticalAlignment = Alignment.CenterVertically
    ) {
        Box(
            modifier = Modifier
                .size(6.dp)
                .clip(CircleShape)
                .background(fg)
        )
        Spacer(Modifier.width(6.dp))
        Text(label, color = fg, fontSize = 11.sp, fontWeight = FontWeight.SemiBold)
    }
}

@Composable
private fun NowPlayingCard(status: ServerStatus) {
    Card(
        shape = RoundedCornerShape(20.dp),
        colors = CardDefaults.cardColors(containerColor = CardDark),
        border = BorderStroke(1.dp, BorderDark)
    ) {
        Column(
            modifier = Modifier
                .fillMaxWidth()
                .background(
                    Brush.linearGradient(
                        listOf(Color(0xFF1A2440), CardDark, Color(0xFF121C2D))
                    )
                )
                .padding(18.dp)
        ) {
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                Text(
                    "NOW PLAYING",
                    fontSize = 11.sp,
                    fontWeight = FontWeight.Bold,
                    color = SkyAccent,
                    letterSpacing = 1.2.sp
                )
                Text(
                    if (status.isPlaying) "PLAYING" else "PAUSED",
                    fontSize = 10.sp,
                    fontWeight = FontWeight.SemiBold,
                    color = if (status.isPlaying) SpotifyGreen else TextMuted,
                    letterSpacing = 0.8.sp
                )
            }
            Spacer(Modifier.height(8.dp))
            Text(
                status.trackTitle,
                fontSize = 21.sp,
                fontWeight = FontWeight.Bold,
                color = TextPrimary,
                maxLines = 1,
                overflow = TextOverflow.Ellipsis
            )
            Text(
                status.trackArtist,
                fontSize = 13.sp,
                color = TextMuted,
                maxLines = 1,
                overflow = TextOverflow.Ellipsis
            )
            Spacer(Modifier.height(14.dp))
            Row(
                modifier = Modifier
                    .fillMaxWidth()
                    .clip(RoundedCornerShape(12.dp))
                    .background(CardInner),
                verticalAlignment = Alignment.CenterVertically
            ) {
                Box(
                    modifier = Modifier
                        .width(3.dp)
                        .height(42.dp)
                        .background(Brush.verticalGradient(listOf(SkyAccent, IndigoAccent)))
                )
                Text(
                    status.currentLyric,
                    color = TextPrimary,
                    fontSize = 14.sp,
                    fontWeight = FontWeight.Medium,
                    modifier = Modifier.padding(horizontal = 12.dp, vertical = 10.dp)
                )
            }
        }
    }
}

@Composable
private fun SectionCard(title: String, content: @Composable () -> Unit) {
    Card(
        shape = RoundedCornerShape(20.dp),
        colors = CardDefaults.cardColors(containerColor = CardDark),
        border = BorderStroke(1.dp, BorderDark)
    ) {
        Column(modifier = Modifier.padding(16.dp)) {
            Text(
                title,
                fontSize = 11.sp,
                fontWeight = FontWeight.SemiBold,
                color = TextMuted,
                letterSpacing = 1.1.sp
            )
            Spacer(Modifier.height(12.dp))
            content()
        }
    }
}

@Composable
private fun ModeTile(
    label: String,
    painter: Painter,
    selected: Boolean,
    modifier: Modifier = Modifier,
    onClick: () -> Unit
) {
    val bg by animateColorAsState(if (selected) Color(0x2E38BDF8) else CardInner, label = "modeBg")
    val border by animateColorAsState(if (selected) SkyAccent else BorderDark, label = "modeBorder")
    val fg = if (selected) SkyAccent else TextPrimary

    Surface(
        onClick = onClick,
        modifier = modifier.height(62.dp),
        shape = RoundedCornerShape(14.dp),
        color = bg,
        border = BorderStroke(1.5.dp, border)
    ) {
        Row(
            modifier = Modifier.fillMaxSize(),
            horizontalArrangement = Arrangement.Center,
            verticalAlignment = Alignment.CenterVertically
        ) {
            Icon(painter = painter, contentDescription = label, tint = fg, modifier = Modifier.size(20.dp))
            Spacer(Modifier.width(8.dp))
            Text(label, color = fg, fontWeight = FontWeight.Bold, fontSize = 16.sp)
        }
    }
}

@Composable
private fun ClockFaceTile(
    label: String,
    selected: Boolean,
    modifier: Modifier = Modifier,
    onClick: () -> Unit
) {
    val bg by animateColorAsState(if (selected) Color(0x2E1DB954) else CardInner, label = "faceBg")
    val border by animateColorAsState(if (selected) SpotifyGreen else BorderDark, label = "faceBorder")
    val fg = if (selected) SpotifyGreen else TextPrimary

    Surface(
        onClick = onClick,
        modifier = modifier.height(48.dp),
        shape = RoundedCornerShape(12.dp),
        color = bg,
        border = BorderStroke(1.dp, border)
    ) {
        Row(
            modifier = Modifier.fillMaxSize().padding(horizontal = 12.dp),
            horizontalArrangement = Arrangement.Center,
            verticalAlignment = Alignment.CenterVertically
        ) {
            Icon(
                painter = painterResource(R.drawable.ic_clock),
                contentDescription = label,
                tint = fg,
                modifier = Modifier.size(17.dp)
            )
            Spacer(Modifier.width(8.dp))
            Text(label, color = fg, fontWeight = FontWeight.SemiBold, fontSize = 14.sp)
        }
    }
}

@Composable
private fun ServerSettingsDialog(
    currentUrl: String,
    onDismiss: () -> Unit,
    onSave: (String) -> Unit
) {
    var text by remember { mutableStateOf(currentUrl) }
    AlertDialog(
        onDismissRequest = onDismiss,
        containerColor = CardDark,
        title = { Text("Server URL", color = TextPrimary) },
        text = {
            Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                Text(
                    "Choose a preset or enter your FastAPI server address:",
                    color = TextMuted,
                    fontSize = 13.sp
                )
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.spacedBy(8.dp)
                ) {
                    OutlinedButton(
                        onClick = { text = "https://cinelyrics.onrender.com" },
                        modifier = Modifier.weight(1f)
                    ) {
                        Text("Render", color = SkyAccent, fontSize = 12.sp)
                    }
                    OutlinedButton(
                        onClick = { text = "http://10.147.179.224:8000" },
                        modifier = Modifier.weight(1f)
                    ) {
                        Text("Local LAN", color = TextPrimary, fontSize = 12.sp)
                    }
                }
                OutlinedTextField(
                    value = text,
                    onValueChange = { text = it },
                    singleLine = true,
                    placeholder = { Text("https://cinelyrics.onrender.com") }
                )
            }
        },
        confirmButton = {
            Button(
                onClick = { onSave(text) },
                colors = ButtonDefaults.buttonColors(containerColor = SpotifyGreen)
            ) {
                Text("Save", color = Color.White)
            }
        },
        dismissButton = {
            TextButton(onClick = onDismiss) {
                Text("Cancel", color = TextMuted)
            }
        }
    )
}

@Composable
private fun EspWifiSetupDialog(
    onDismiss: () -> Unit,
    onDone: (String) -> Unit
) {
    val scope = rememberCoroutineScope()
    var ssid by remember { mutableStateOf("") }
    var pass by remember { mutableStateOf("") }
    var wsHost by remember { mutableStateOf("cinelyrics.onrender.com") }
    var wsPort by remember { mutableStateOf("443") }
    var networks by remember { mutableStateOf<List<WifiNetwork>>(emptyList()) }
    var infoMsg by remember { mutableStateOf("Hold D5 on boot, connect to 'CineLyric-Setup' Wi-Fi, then tap Scan.") }
    var busy by remember { mutableStateOf(false) }

    AlertDialog(
        onDismissRequest = onDismiss,
        containerColor = CardDark,
        title = { Text("ESP8266 Wi-Fi Setup", color = TextPrimary) },
        text = {
            Column(
                modifier = Modifier.verticalScroll(rememberScrollState()),
                verticalArrangement = Arrangement.spacedBy(8.dp)
            ) {
                Text(infoMsg, color = TextMuted, fontSize = 12.sp)
                OutlinedButton(
                    onClick = {
                        busy = true
                        infoMsg = "Scanning 2.4GHz networks..."
                        scope.launch {
                            val res = ApiClient.scanEspWifi()
                            busy = false
                            if (res.ok) {
                                networks = res.networks
                                if (ssid.isBlank() && res.currentSsid.isNotBlank()) ssid = res.currentSsid
                                if (res.currentHost.isNotBlank()) wsHost = res.currentHost
                                wsPort = res.currentPort.toString()
                                infoMsg = "Found ${networks.size} networks. Tap one below:"
                            } else {
                                infoMsg = res.error
                            }
                        }
                    },
                    enabled = !busy,
                    modifier = Modifier.fillMaxWidth()
                ) {
                    Text(if (busy) "Working..." else "Scan ESP8266 Wi-Fi", color = SkyAccent)
                }

                if (networks.isNotEmpty()) {
                    Column(verticalArrangement = Arrangement.spacedBy(4.dp)) {
                        networks.take(5).forEach { net ->
                            Surface(
                                onClick = { ssid = net.ssid },
                                shape = RoundedCornerShape(8.dp),
                                color = if (ssid == net.ssid) Color(0x2E1DB954) else CardInner,
                                border = BorderStroke(1.dp, if (ssid == net.ssid) SpotifyGreen else BorderDark)
                            ) {
                                Row(
                                    modifier = Modifier.fillMaxWidth().padding(horizontal = 10.dp, vertical = 8.dp),
                                    horizontalArrangement = Arrangement.SpaceBetween
                                ) {
                                    Text(net.ssid, color = TextPrimary, fontSize = 13.sp)
                                    Text("${net.rssi} dBm", color = TextMuted, fontSize = 12.sp)
                                }
                            }
                        }
                    }
                }

                OutlinedTextField(
                    value = ssid,
                    onValueChange = { ssid = it },
                    label = { Text("Wi-Fi SSID") },
                    singleLine = true
                )
                OutlinedTextField(
                    value = pass,
                    onValueChange = { pass = it },
                    label = { Text("Wi-Fi Password") },
                    singleLine = true
                )
                OutlinedTextField(
                    value = wsHost,
                    onValueChange = { wsHost = it },
                    label = { Text("Server Host") },
                    singleLine = true
                )
                OutlinedTextField(
                    value = wsPort,
                    onValueChange = { wsPort = it },
                    label = { Text("Port (443 Render / 8000 Local)") },
                    singleLine = true
                )
            }
        },
        confirmButton = {
            Button(
                enabled = !busy && ssid.isNotBlank(),
                onClick = {
                    busy = true
                    scope.launch {
                        val port = wsPort.toIntOrNull() ?: 443
                        val res = ApiClient.saveEspWifi(ssid, pass, wsHost, port)
                        busy = false
                        if (res.ok) {
                            onDone(res.message)
                        } else {
                            infoMsg = res.message
                        }
                    }
                },
                colors = ButtonDefaults.buttonColors(containerColor = SpotifyGreen)
            ) {
                Text("Save & Reboot", color = Color.White)
            }
        },
        dismissButton = {
            TextButton(onClick = onDismiss) {
                Text("Cancel", color = TextMuted)
            }
        }
    )
}
