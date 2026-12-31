package com.paoebyte.lillyflip;

import android.app.Activity;
import android.os.Bundle;

/** Tela vazia que fecha na hora: faz a MainActivity passar por onResume de novo (ver Social.connect). */
public final class Relay extends Activity {
    @Override protected void onCreate(Bundle state) { super.onCreate(state); finish(); }
}
