package com.gp50.ultimate

import android.content.Context
import android.media.midi.MidiDevice
import android.media.midi.MidiManager
import android.media.midi.MidiReceiver
import android.os.Handler
import android.os.Looper

/** Recebe CC e Program Change de qualquer dispositivo MIDI USB. Não envia nada (sem SysEx). */
class MidiInput(ctx: Context, private val onMsg: (status: Int, d1: Int, d2: Int) -> Unit) {
    private val mm = ctx.getSystemService(Context.MIDI_SERVICE) as MidiManager
    private val open = mutableListOf<MidiDevice>()
    var names: List<String> = emptyList(); private set

    @Suppress("DEPRECATION")
    fun start(onNames: (List<String>) -> Unit) {
        val infos = mm.devices.filter { it.outputPortCount > 0 }
        names = infos.map { it.properties.getString(android.media.midi.MidiDeviceInfo.PROPERTY_NAME) ?: "MIDI" }
        onNames(names)
        infos.forEach { info ->
            mm.openDevice(info, { dev ->
                dev ?: return@openDevice
                open += dev
                dev.openOutputPort(0)?.connect(object : MidiReceiver() {
                    override fun onSend(d: ByteArray, o: Int, c: Int, t: Long) {
                        var i = o; val end = o + c
                        while (i < end) {
                            when (d[i].toInt() and 0xF0) {
                                0xB0 -> { if (i + 2 < end) onMsg(0xB0, d[i + 1].toInt() and 0x7F, d[i + 2].toInt() and 0x7F); i += 3 }
                                0xC0 -> { if (i + 1 < end) onMsg(0xC0, d[i + 1].toInt() and 0x7F, 0); i += 2 }
                                else -> i++
                            }
                        }
                    }
                })
            }, Handler(Looper.getMainLooper()))
        }
    }
    fun stop() { open.forEach { runCatching { it.close() } }; open.clear() }
}
