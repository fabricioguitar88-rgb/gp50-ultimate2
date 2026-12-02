package com.gp50.ultimate

data class Scene(val name: String, val drive: Int, val delay: Boolean, val boost: Boolean, val reverb: Float, val delayTime: Float = .38f, val feedback: Float = .4f)
data class Live(val drive: Int = 0, val delay: Boolean = false, val boost: Boolean = false)

val DefaultScenes = listOf(
    Scene("CLEAN", 0, false, false, .15f), Scene("CLEAN AMBIENTE", 0, false, false, .45f),
    Scene("CRUNCH", 1, false, false, .15f), Scene("DRIVE", 2, false, false, .15f),
    Scene("DRIVE + DELAY", 2, true, false, .2f), Scene("SOLO", 2, true, true, .3f),
    Scene("SOLO + BOOST", 2, false, true, .2f), Scene("AMBIENT", 0, true, false, .7f, .55f, .55f),
)

/** Lógica pura dos footswitches (sem Android), com relógio injetado para teste. */
class FootswitchEngine(
    private val scenes: List<Scene>,
    private val longMs: Long = 500,
    private val debounceMs: Long = 40,
    private val onChange: (Int, Live) -> Unit,
) {
    var scene = 0; private set
    var live = Live(scenes[0].drive, scenes[0].delay, scenes[0].boost); private set
    private class Held(val t: Long) { var long = false }
    private val held = mutableMapOf<Char, Held>()
    private val lastUp = mutableMapOf<Char, Long>()

    fun load(i: Int) {
        scene = ((i % scenes.size) + scenes.size) % scenes.size
        val s = scenes[scene]; live = Live(s.drive, s.delay, s.boost); onChange(scene, live)
    }
    fun press(k: Char, now: Long) {
        if (held.containsKey(k)) return
        if (lastUp[k]?.let { now - it < debounceMs } == true) return
        held[k] = Held(now)
    }
    fun tick(now: Long) {
        for ((k, h) in held) if (!h.long && now - h.t >= longMs) { h.long = true; load(scene + if (k == 'A') -1 else 1) }
    }
    fun release(k: Char, now: Long) {
        tick(now)
        val h = held.remove(k) ?: return
        lastUp[k] = now
        if (!h.long) if (k == 'A') tapA() else tapB()
    }
    fun tapA() { live = live.copy(drive = (live.drive + 1) % 3); onChange(scene, live) }
    fun tapB() {
        live = when {
            !live.delay && !live.boost -> live.copy(delay = true)
            live.delay && !live.boost -> live.copy(boost = true)
            else -> live.copy(delay = false, boost = false)
        }
        onChange(scene, live)
    }
}
