package com.gp50.ultimate

import android.Manifest
import android.media.AudioDeviceInfo
import android.media.AudioManager
import android.os.Bundle
import android.os.SystemClock
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.border
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.isSystemInDarkTheme
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.unit.dp
import kotlinx.coroutines.delay

/** Perfis do Global EQ: ganhos de Low Shelf, Low Mid, High Mid, High Shelf (pontos de partida). */
val EqProfiles = listOf(
    "FLAT" to floatArrayOf(0f, 0f, 0f, 0f), "HEADPHONES" to floatArrayOf(1f, -1f, -1.5f, -2f),
    "STUDIO MONITORS" to floatArrayOf(0f, 0f, .5f, -1f), "PA / LIVE" to floatArrayOf(-2f, -1f, 1.5f, 0f),
    "GUITAR AMP RETURN" to floatArrayOf(-1f, 0f, -1f, -2f), "DARK ROOM" to floatArrayOf(-1f, 0f, 1f, 3f),
    "BRIGHT ROOM" to floatArrayOf(2f, 0f, -1f, -3f),
)

class MainActivity : ComponentActivity() {
    private var scene by mutableIntStateOf(0)
    private var live by mutableStateOf(Live())
    private var midiNames by mutableStateOf(listOf<String>())
    private var audioOn by mutableStateOf(false)
    private var audioMsg by mutableStateOf("Áudio parado")
    private var eqOn by mutableStateOf(true)
    private var prof by mutableIntStateOf(0)
    private val engine = FootswitchEngine(DefaultScenes) { s, l -> scene = s; live = l; pushLive() }
    private lateinit var midi: MidiInput
    private val perm = registerForActivityResult(ActivityResultContracts.RequestPermission()) {
        if (it) startAudio() else audioMsg = "Permissão de microfone negada"
    }

    private fun pushLive() {  // só altera alvos do motor: Delay/Reverb continuam com suas caudas
        val s = DefaultScenes[scene]
        AudioEngine.setLive(live.drive, live.delay, live.boost, s.reverb, s.delayTime, s.feedback)
    }
    private fun pushEq() {  // o Global EQ nunca é tocado por troca de cena
        val g = EqProfiles[prof].second
        AudioEngine.setEq(eqOn, 0f, floatArrayOf(60f, 120f, 400f, 2000f, 6000f, 12000f),
            floatArrayOf(0f, g[0], g[1], g[2], g[3], 0f), floatArrayOf(.7f, .7f, 1f, 1f, .7f, .7f))
    }
    private fun startAudio() {
        val am = getSystemService(AudioManager::class.java)
        fun usb(f: Int) = am.getDevices(f).firstOrNull { it.type == AudioDeviceInfo.TYPE_USB_DEVICE || it.type == AudioDeviceInfo.TYPE_USB_HEADSET }
        val i = usb(AudioManager.GET_DEVICES_INPUTS); val o = usb(AudioManager.GET_DEVICES_OUTPUTS)
        pushLive(); pushEq()
        audioOn = AudioEngine.start(i?.id ?: 0, o?.id ?: 0)
        audioMsg = if (audioOn) "Ativo · ${AudioEngine.info()} · " + (if (i != null) "entrada USB" else "entrada padrão") else "Falha ao abrir os streams de áudio"
    }
    private fun stopAudio() { AudioEngine.stop(); audioOn = false; audioMsg = "Áudio parado" }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        midi = MidiInput(this) { st, d1, d2 ->
            runOnUiThread {
                if (st == 0xB0 && d2 > 0) when (d1) {
                    80 -> engine.tapA(); 81 -> engine.tapB()
                    82 -> engine.load(engine.scene - 1); 83 -> engine.load(engine.scene + 1)
                }
                if (st == 0xC0 && d1 < DefaultScenes.size) engine.load(d1)
            }
        }
        pushLive(); pushEq()
        setContent {
            MaterialTheme(colorScheme = if (isSystemInDarkTheme()) darkColorScheme() else lightColorScheme()) { Surface(Modifier.fillMaxSize()) { Live() } }
        }
    }
    override fun onStart() { super.onStart(); midi.start { midiNames = it } }
    override fun onStop() { midi.stop(); stopAudio(); super.onStop() }

    @Composable
    private fun Live() {
        LaunchedEffect(Unit) { while (true) { engine.tick(SystemClock.uptimeMillis()); delay(20) } }
        Column(Modifier.fillMaxSize().systemBarsPadding().padding(12.dp), verticalArrangement = Arrangement.spacedBy(10.dp)) {
            Text("${scene + 1} · ${DefaultScenes[scene].name}", style = MaterialTheme.typography.headlineLarge)
            for (row in DefaultScenes.indices.chunked(4)) Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                row.forEach { i ->
                    val m = Modifier.weight(1f)
                    if (i == scene) Button({ engine.load(i) }, m) { Text("${i + 1}") } else OutlinedButton({ engine.load(i) }, m) { Text("${i + 1}") }
                }
            }
            Row(Modifier.weight(1f), horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                Pad('A', "A · DRIVE", listOf("OFF", "DRIVE 1", "DRIVE 2")[live.drive], live.drive > 0, Modifier.weight(1f))
                val b = if (live.delay) (if (live.boost) "DELAY + BOOST" else "DELAY") else (if (live.boost) "BOOST" else "OFF")
                Pad('B', "B · DELAY", b, live.delay || live.boost, Modifier.weight(1f))
            }
            Row(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalAlignment = Alignment.CenterVertically) {
                Button({ if (audioOn) stopAudio() else perm.launch(Manifest.permission.RECORD_AUDIO) }) { Text(if (audioOn) "Desligar áudio" else "Ligar áudio") }
                OutlinedButton({ eqOn = !eqOn; pushEq() }) { Text("EQ " + if (eqOn) "ligado" else "desligado") }
                OutlinedButton({ prof = (prof + 1) % EqProfiles.size; pushEq() }) { Text(EqProfiles[prof].first) }
            }
            Text(audioMsg, style = MaterialTheme.typography.bodySmall)
            Text(if (midiNames.isEmpty()) "MIDI: nenhum dispositivo USB" else "MIDI: " + midiNames.joinToString(), style = MaterialTheme.typography.bodySmall)
        }
    }

    @Composable
    private fun Pad(key: Char, title: String, state: String, on: Boolean, mod: Modifier) {
        val c = if (on) MaterialTheme.colorScheme.tertiary else MaterialTheme.colorScheme.outline
        Column(
            mod.fillMaxHeight().border(3.dp, c, RoundedCornerShape(16.dp)).pointerInput(key) {
                detectTapGestures(onPress = { engine.press(key, SystemClock.uptimeMillis()); tryAwaitRelease(); engine.release(key, SystemClock.uptimeMillis()) })
            },
            verticalArrangement = Arrangement.Center, horizontalAlignment = Alignment.CenterHorizontally,
        ) { Text(title, style = MaterialTheme.typography.headlineMedium); Text(state, style = MaterialTheme.typography.titleLarge) }
    }
}
