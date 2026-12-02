#include <jni.h>
#include <oboe/Oboe.h>
#include <string>
#include "Dsp.h"

class Audio : public oboe::AudioStreamDataCallback {
 public:
  gp::Engine eng;
  bool start(int inDev, int outDev) {
    stop();
    oboe::AudioStreamBuilder ob;
    ob.setDirection(oboe::Direction::Output)->setPerformanceMode(oboe::PerformanceMode::LowLatency)
        ->setSharingMode(oboe::SharingMode::Exclusive)->setFormat(oboe::AudioFormat::Float)->setChannelCount(2)
        ->setDeviceId(outDev)->setDataCallback(this);
    if (ob.openStream(out) != oboe::Result::OK) return false;
    oboe::AudioStreamBuilder ib;
    ib.setDirection(oboe::Direction::Input)->setPerformanceMode(oboe::PerformanceMode::LowLatency)
        ->setSharingMode(oboe::SharingMode::Exclusive)->setFormat(oboe::AudioFormat::Float)->setChannelCount(1)
        ->setSampleRate(out->getSampleRate())->setSampleRateConversionQuality(oboe::SampleRateConversionQuality::Medium)
        ->setInputPreset(oboe::InputPreset::Unprocessed)->setDeviceId(inDev);
    if (ib.openStream(in) != oboe::Result::OK) { out->close(); out.reset(); return false; }
    eng.init((float)out->getSampleRate());
    out->setBufferSizeInFrames(out->getFramesPerBurst() * 2);
    in->requestStart(); out->requestStart();
    return true;
  }
  void stop() {
    for (auto* s : {&out, &in}) if (*s) { (*s)->requestStop(); (*s)->close(); s->reset(); }
  }
  std::string info() {
    if (!out) return "parado";
    return std::to_string(out->getSampleRate()) + " Hz, burst " + std::to_string(out->getFramesPerBurst()) +
           ", buffer " + std::to_string(out->getBufferSizeInFrames());
  }
  oboe::DataCallbackResult onAudioReady(oboe::AudioStream*, void* data, int32_t n) override {
    float* o = static_cast<float*>(data);
    for (int32_t done = 0; done < n;) {
      int c = std::min<int32_t>(kMax, n - done), got = 0;
      if (in) { auto r = in->read(ib, c, 0); if (r && r.value() > 0) got = r.value(); }
      std::fill(ib + got, ib + c, 0.f);
      eng.process(ib, lb, rb, c);
      for (int i = 0; i < c; i++) { o[2 * (done + i)] = lb[i]; o[2 * (done + i) + 1] = rb[i]; }
      done += c;
    }
    return oboe::DataCallbackResult::Continue;
  }
 private:
  static constexpr int kMax = 2048;
  std::shared_ptr<oboe::AudioStream> in, out;
  float ib[kMax], lb[kMax], rb[kMax];
};
static Audio gAudio;

extern "C" {
JNIEXPORT jboolean JNICALL Java_com_gp50_ultimate_AudioEngine_start(JNIEnv*, jobject, jint i, jint o) { return gAudio.start(i, o); }
JNIEXPORT void JNICALL Java_com_gp50_ultimate_AudioEngine_stop(JNIEnv*, jobject) { gAudio.stop(); }
JNIEXPORT void JNICALL Java_com_gp50_ultimate_AudioEngine_setLive(JNIEnv*, jobject, jint d, jboolean dl, jboolean b, jfloat r, jfloat t, jfloat f) {
  gAudio.eng.setLive(d, dl, b, r, t, f);
}
JNIEXPORT void JNICALL Java_com_gp50_ultimate_AudioEngine_setEq(JNIEnv* e, jobject, jboolean on, jfloat out, jfloatArray f, jfloatArray g, jfloatArray q) {
  float F[6], G[6], Q[6];
  e->GetFloatArrayRegion(f, 0, 6, F); e->GetFloatArrayRegion(g, 0, 6, G); e->GetFloatArrayRegion(q, 0, 6, Q);
  gAudio.eng.setEq(on, out, F, G, Q);
}
JNIEXPORT jstring JNICALL Java_com_gp50_ultimate_AudioEngine_info(JNIEnv* e, jobject) { return e->NewStringUTF(gAudio.info().c_str()); }
}
