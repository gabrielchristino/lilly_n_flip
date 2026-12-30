#include <jni.h>
#include "port.h"
#define FN(r, n) JNIEXPORT r JNICALL Java_io_github_gabrielchristino_lillyflip_Core_##n

FN(void, init)(JNIEnv *env, jclass cls, jstring path) {
    (void)cls;
    const char *p = (*env)->GetStringUTFChars(env, path, 0);
    port_init(p);
    if (p) (*env)->ReleaseStringUTFChars(env, path, p);
}
FN(void, frame)(JNIEnv *env, jclass cls, jint keys, jobject rgba, jshortArray pcm) {
    (void)cls;
    jshort samples[PORT_SAMPLES];
    port_frame(keys, (*env)->GetDirectBufferAddress(env, rgba), samples);
    (*env)->SetShortArrayRegion(env, pcm, 0, PORT_SAMPLES, samples);
}
FN(void, pause)(JNIEnv *env, jclass cls) { (void)env; (void)cls; port_pause(); }
FN(jboolean, back)(JNIEnv *env, jclass cls) { (void)env; (void)cls; return port_back(); }
FN(void, touch)(JNIEnv *env, jclass cls, jboolean on) { (void)env; (void)cls; port_touch(on); }
FN(jint, ui)(JNIEnv *env, jclass cls) { (void)env; (void)cls; return port_ui(); }
FN(jboolean, tap)(JNIEnv *env, jclass cls, jint x, jint y) { (void)env; (void)cls; return port_tap(x, y); }
FN(void, width)(JNIEnv *env, jclass cls, jint w) { (void)env; (void)cls; port_width(w); }
