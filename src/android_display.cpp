// Android: the second screen's surface and touches (companion.h), from CompanionDisplay.java. The Java side shows
// a Presentation on the second display with a SurfaceView and passes its Surface here; we copy each picture into it
// (ANativeWindow, RGBA). Calls come from the Java UI thread; Post comes from SDL's thread - one lock.
#include <android/native_window.h>
#include <android/native_window_jni.h>
#include <jni.h>

#include <cstdint>
#include <cstring>
#include <deque>
#include <mutex>

#include "companion.h"
#include "log.h"

namespace {

std::mutex g_mutex;
ANativeWindow* g_window = nullptr;
int g_w = 0, g_h = 0;
std::deque<companion::platform::TouchEvent> g_touches;

}  // namespace

extern "C" {

JNIEXPORT void JNICALL Java_io_github_mightyflub_llamasoftatari_CompanionDisplay_nativeSetSurface(JNIEnv* env, jclass,
                                                                                                   jobject surface,
                                                                                                   jint w, jint h) {
  std::lock_guard<std::mutex> lock(g_mutex);
  if (g_window) ANativeWindow_release(g_window), g_window = nullptr;
  g_w = g_h = 0;
  g_touches.clear();
  if (!surface || w <= 0 || h <= 0) return;
  g_window = ANativeWindow_fromSurface(env, surface);
  if (!g_window) return;
  ANativeWindow_setBuffersGeometry(g_window, w, h, WINDOW_FORMAT_RGBA_8888);
  g_w = w, g_h = h;
}

JNIEXPORT void JNICALL Java_io_github_mightyflub_llamasoftatari_CompanionDisplay_nativeTouch(JNIEnv*, jclass, jfloat x,
                                                                                              jfloat y, jint phase) {
  std::lock_guard<std::mutex> lock(g_mutex);
  if (g_touches.size() < 256) g_touches.push_back({x, y, int(phase)});
}

}  // extern "C"

namespace companion::platform {

bool Size(int* w, int* h) {
  std::lock_guard<std::mutex> lock(g_mutex);
  if (!g_window) return false;
  *w = g_w, *h = g_h;
  return true;
}

void Post(const void* rgba, int w, int h, int pitch) {
  std::lock_guard<std::mutex> lock(g_mutex);
  if (!g_window) return;
  ANativeWindow_Buffer buf;
  if (ANativeWindow_lock(g_window, &buf, nullptr) != 0) return;
  const int rows = h < buf.height ? h : buf.height, cols = w < buf.width ? w : buf.width;
  for (int y = 0; y < rows; ++y)
    memcpy(static_cast<uint8_t*>(buf.bits) + size_t(y) * size_t(buf.stride) * 4,
           static_cast<const uint8_t*>(rgba) + size_t(y) * size_t(pitch), size_t(cols) * 4);
  ANativeWindow_unlockAndPost(g_window);
}

bool PopTouch(TouchEvent* t) {
  std::lock_guard<std::mutex> lock(g_mutex);
  if (g_touches.empty()) return false;
  *t = g_touches.front();
  g_touches.pop_front();
  return true;
}

}  // namespace companion::platform
