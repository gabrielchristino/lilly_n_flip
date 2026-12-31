package com.paoebyte.lillyflip;

import android.app.Application;

/**
 * O Play Games entra sozinho na conta quando ve a tela do jogo ser criada. Por isso o SDK tem de ser ligado aqui,
 * antes da MainActivity; ligado dentro dela, perde a vez e o jogo pede para entrar toda vez que abre.
 */
public final class App extends Application {
    @Override public void onCreate() { super.onCreate(); Social.start(this); }
}
