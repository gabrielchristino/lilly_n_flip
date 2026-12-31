#include <jni.h>
#include "port.h"
#define FN(r, n) JNIEXPORT r JNICALL Java_com_paoebyte_lillyflip_Core_##n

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
FN(void, language)(JNIEnv *env, jclass cls, jboolean pt) { (void)env; (void)cls; port_language(pt); }
FN(jboolean, portuguese)(JNIEnv *env, jclass cls) { (void)env; (void)cls; return port_portuguese(); }
FN(jint, ui)(JNIEnv *env, jclass cls) { (void)env; (void)cls; return port_ui(); }
FN(jboolean, tap)(JNIEnv *env, jclass cls, jint x, jint y) { (void)env; (void)cls; return port_tap(x, y); }
FN(void, friends)(JNIEnv *env, jclass cls, jint mode, jobjectArray names, jintArray scores, jstring passed) {
    (void)cls;
    const char *text[25], *who = (*env)->GetStringUTFChars(env, passed, 0);
    jstring ref[25];
    jint value[25];
    int n = (*env)->GetArrayLength(env, names), total = 0;
    if (n > 25) n = 25;
    (*env)->GetIntArrayRegion(env, scores, 0, n, value);
    for (; total < n; total++) {
        ref[total] = (*env)->GetObjectArrayElement(env, names, total);
        text[total] = (*env)->GetStringUTFChars(env, ref[total], 0);
    }
    port_friends(mode != 0, n, text, (const int *)value, who);
    while (total--) { if (text[total]) (*env)->ReleaseStringUTFChars(env, ref[total], text[total]); (*env)->DeleteLocalRef(env, ref[total]); }
    if (who) (*env)->ReleaseStringUTFChars(env, passed, who);
}
FN(jint, event)(JNIEnv *env, jclass cls) { (void)env; (void)cls; return port_event(); }
FN(void, status)(JNIEnv *env, jclass cls, jint status) { (void)env; (void)cls; port_status(status); }
FN(jint, best)(JNIEnv *env, jclass cls, jint mode) { (void)env; (void)cls; return port_best(mode); }
FN(void, invited)(JNIEnv *env, jclass cls) { (void)env; (void)cls; port_invited(); }
FN(void, width)(JNIEnv *env, jclass cls, jint w) { (void)env; (void)cls; port_width(w); }
