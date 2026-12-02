package com.gp50.ultimate

/** Ponte JNI para o motor C++ (Oboe). Os setters podem ser chamados antes de start(). */
object AudioEngine {
    init { System.loadLibrary("gp50engine") }
    external fun start(inDev: Int, outDev: Int): Boolean
    external fun stop()
    external fun setLive(drive: Int, delay: Boolean, boost: Boolean, rev: Float, dt: Float, fb: Float)
    external fun setEq(on: Boolean, outDb: Float, f: FloatArray, g: FloatArray, q: FloatArray)
    external fun info(): String
}
