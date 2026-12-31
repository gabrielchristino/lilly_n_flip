package com.paoebyte.lillyflip;

import android.app.Activity;
import android.app.Application;
import android.app.PendingIntent;
import android.content.Context;
import android.content.Intent;
import android.content.IntentSender;
import android.content.SharedPreferences;
import android.content.pm.ActivityInfo;
import android.net.Uri;
import android.os.SystemClock;
import android.util.Log;
import android.widget.Toast;
import com.google.android.gms.common.api.ResolvableApiException;
import com.google.android.gms.games.AnnotatedData;
import com.google.android.gms.games.LeaderboardsClient;
import com.google.android.gms.games.PlayGames;
import com.google.android.gms.games.PlayGamesSdk;
import com.google.android.gms.games.Player;
import com.google.android.gms.games.leaderboard.LeaderboardScore;
import com.google.android.gms.games.leaderboard.LeaderboardVariant;
import com.google.android.gms.tasks.Task;
import com.google.android.gms.tasks.Tasks;
import java.text.Normalizer;
import java.util.ArrayList;
import java.util.HashSet;
import java.util.List;
import java.util.Locale;
import java.util.Set;

/**
 * Ranking de amigos dos modos Fases e Endless pelo Google Play Games. Vem desligado: o SDK so e iniciado depois
 * que um adulto liga a opcao (as telas e a pergunta ficam em friends.c). Tudo na thread da interface.
 */
final class Social {
    private static final String TAG = "LillyFlip", LINK = "https://gabrielchristino.github.io/lilly_n_flip/friend.html#p=";
    private static final String ON = "on", BELOW = "below", WHEN = "when";
    private static final int CONSENT = 71, SCREEN = 72, COMPARE = 73, MAX = 25;
    private static final long MONTH = 30L * 24 * 3600 * 1000;       // limite do Google para guardar dados de amigos
    private static boolean started;                                 // o SDK e unico no processo

    private final Activity activity;
    private final GameView game;
    private final SharedPreferences prefs;
    private PendingIntent consent;
    private String inviter;                     // quem mandou o link que abriu o jogo
    private boolean adding;                     // o adulto aceitou, falta entrar na conta
    private boolean visible;
    private boolean asking;                     // entrar assim que a tela voltar (ver connect)
    private int round;                          // descarta respostas de pedidos antigos
    private long last = -600000;

    Social(Activity activity, GameView game) {
        this.activity = activity;
        this.game = game;
        prefs = prefs(activity);
    }

    private static SharedPreferences prefs(Context c) { return c.getSharedPreferences("friends", Context.MODE_PRIVATE); }

    /** Ao abrir o jogo (ver App): so liga o SDK se um adulto ja ativou o ranking. */
    static void start(Application app) { if (prefs(app).getBoolean(ON, false)) init(app); }

    private static void init(Context app) {
        if (started) return;
        try { PlayGamesSdk.initialize(app); started = true; }
        catch (RuntimeException e) { Log.w(TAG, "play games", e); }
    }

    private boolean on() { return prefs.getBoolean(ON, false); }
    private String board(int mode) { return activity.getString(mode == Core.STAGES ? R.string.leaderboard_stages : R.string.leaderboard_endless); }
    private LeaderboardsClient boards() { return PlayGames.getLeaderboardsClient(activity); }

    void resume() {
        visible = true;
        activity.setRequestedOrientation(ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE);     // volta do perfil (ver show)
        if (asking) { asking = false; if (on()) connect(true); }
        else if (on() && SystemClock.elapsedRealtime() - last > 60000) connect(false);
    }

    void pause() { visible = false; }

    /** Link de amigo: a pagina do convite (friend.html#p=ID) ou lillyflip://friend?p=ID. So guarda o codigo; o jogo pergunta antes de qualquer coisa. */
    void open(Intent intent) {
        Uri u = intent == null ? null : intent.getData();
        if (u == null || !u.isHierarchical()) return;
        String id = null;
        if (u.toString().startsWith(LINK)) id = Uri.decode(u.toString().substring(LINK.length()));
        else if ("lillyflip".equals(u.getScheme()) && "friend".equals(u.getHost())) id = u.getQueryParameter("p");
        if (id == null || !id.matches("[A-Za-z0-9_-]{4,64}")) return;
        inviter = id;
        game.invited();
    }

    /** Pedidos do jogo (Core.EV_*). */
    void handle(int events) {
        if ((events & Core.EV_OFF) != 0) { turnOff(); return; }
        if ((events & Core.EV_ADD) != 0) adding = inviter != null;
        if ((events & (Core.EV_ON | Core.EV_ADD)) != 0) {
            prefs.edit().putBoolean(ON, true).apply();
            connect(true);
            return;
        }
        if (!on()) return;
        if ((events & Core.EV_SIGN_IN) != 0) connect(true);
        else if ((events & Core.EV_CONSENT) != 0) askConsent();
        else if ((events & Core.EV_INVITE) != 0) invite();
        else if ((events & (Core.EV_RANKING | Core.EV_RANKING_STAGES)) != 0)
            show(boards().getLeaderboardIntent(board((events & Core.EV_RANKING) != 0 ? Core.ENDLESS : Core.STAGES),
                    LeaderboardVariant.TIME_SPAN_ALL_TIME, LeaderboardVariant.COLLECTION_FRIENDS), SCREEN);
        else if ((events & (Core.EV_REFRESH | Core.EV_BEST)) != 0) connect(false);
    }

    void result(int request) {
        if (request == CONSENT || request == COMPARE) { consent = null; if (on()) connect(false); }
    }

    private void turnOff() {
        round++;
        adding = asking = false; inviter = null; consent = null;
        prefs.edit().clear().apply();
        game.friends(Core.FRIENDS_OFF);
    }

    private void connect(boolean ask) {
        int id = ++round;
        if (last < 0) game.friends(Core.FRIENDS_BUSY);      // o jogo abriu com o ranking ja ligado
        last = SystemClock.elapsedRealtime();
        if (ask) game.friends(Core.FRIENDS_BUSY);
        try {
            if (!started) {
                // O SDK so abre a janela de entrada se tiver visto a tela do jogo abrir ou voltar. Ligado com o
                // jogo ja aberto, ele nao viu: Relay passa na frente e sai, e resume() continua daqui.
                init(activity.getApplicationContext());
                if (started) { asking = true; activity.startActivity(new Intent(activity, Relay.class)); }
                else fail(null);
                return;
            }
            PlayGames.getGamesSignInClient(activity).isAuthenticated().addOnCompleteListener(t -> {
                if (stale(id)) return;
                if (t.isSuccessful() && t.getResult().isAuthenticated()) signedIn(id);
                else if (ask) PlayGames.getGamesSignInClient(activity).signIn().addOnCompleteListener(s -> {
                    if (stale(id)) return;
                    if (s.isSuccessful() && s.getResult().isAuthenticated()) signedIn(id);
                    else {
                        Log.w(TAG, "play games sign-in", s.getException());
                        game.friends(Core.FRIENDS_SIGNED_OUT);
                        Toast.makeText(activity, game.portuguese() ? R.string.sign_in_error_pt : R.string.sign_in_error, Toast.LENGTH_LONG).show();
                    }
                });
                else game.friends(Core.FRIENDS_SIGNED_OUT);
            });
        } catch (RuntimeException e) { fail(e); }
    }

    private boolean stale(int id) { return id != round || !on() || activity.isDestroyed(); }

    private void signedIn(int id) {
        if (adding && inviter != null) {
            String friend = inviter;
            adding = false; inviter = null;
            show(PlayGames.getPlayersClient(activity).getCompareProfileIntent(friend), COMPARE);
        }
        List<Task<?>> sent = new ArrayList<>();
        for (int mode = 0; mode < 2; mode++) {
            int best = game.best(mode);
            String board = board(mode);
            if (best > 0) sent.add(boards().submitScoreImmediate(board, best).addOnCompleteListener(t -> {
                if (!t.isSuccessful()) boards().submitScore(board, best);   // sem rede: o SDK manda depois
            }));
        }
        Tasks.whenAllComplete(sent).addOnCompleteListener(t -> { if (!stale(id)) me(id); });
    }

    private void me(int id) {
        PlayGames.getPlayersClient(activity).getCurrentPlayerId().addOnCompleteListener(t -> {
            if (stale(id)) return;
            if (t.isSuccessful()) load(id, t.getResult()); else fail(t.getException());
        });
    }

    private Task<AnnotatedData<LeaderboardsClient.LeaderboardScores>> top(int mode) {
        return boards().loadTopScores(board(mode), LeaderboardVariant.TIME_SPAN_ALL_TIME, LeaderboardVariant.COLLECTION_FRIENDS, MAX, true);
    }

    private void load(int id, String me) {
        List<Task<AnnotatedData<LeaderboardsClient.LeaderboardScores>>> tops = List.of(top(Core.STAGES), top(Core.ENDLESS));
        Tasks.whenAllComplete(tops).addOnCompleteListener(all -> {
            LeaderboardsClient.LeaderboardScores[] data = new LeaderboardsClient.LeaderboardScores[2];
            Exception error = null;
            boolean missing = false;
            for (int mode = 0; mode < 2; mode++) {
                Task<AnnotatedData<LeaderboardsClient.LeaderboardScores>> t = tops.get(mode);
                if (t.isSuccessful()) data[mode] = t.getResult().get();
                else if (!(error instanceof ResolvableApiException)) error = t.getException();
                missing |= data[mode] == null;
            }
            try {
                if (stale(id)) return;
                if (error instanceof ResolvableApiException) {
                    consent = ((ResolvableApiException) error).getResolution();
                    game.friends(Core.FRIENDS_CONSENT);
                } else if (missing) fail(error);
                else for (int mode = 0; mode < 2; mode++) publish(mode, data[mode], me);
            } finally { for (LeaderboardsClient.LeaderboardScores d : data) if (d != null) d.release(); }
        });
    }

    private void publish(int mode, LeaderboardsClient.LeaderboardScores data, String me) {
        String belowKey = mode == Core.STAGES ? BELOW + "_stages" : BELOW, whenKey = mode == Core.STAGES ? WHEN + "_stages" : WHEN;
        List<String> names = new ArrayList<>();
        List<Integer> scores = new ArrayList<>();
        Set<String> below = new HashSet<>(), before = new HashSet<>();
        if (Math.abs(System.currentTimeMillis() - prefs.getLong(whenKey, 0)) < MONTH) before.addAll(prefs.getStringSet(belowKey, before));
        int best = game.best(mode), top = 0;
        String passed = "";
        for (LeaderboardScore s : data.getScores()) {
            Player p = s.getScoreHolder();
            if (p == null || me.equals(p.getPlayerId())) continue;
            int score = (int) Math.max(0, Math.min(s.getRawScore(), 99999));
            String name = plain(s.getScoreHolderDisplayName());
            names.add(name); scores.add(score);
            if (score <= best) below.add(p.getPlayerId());
            else if (before.contains(p.getPlayerId()) && score > top) { top = score; passed = name; }
        }
        prefs.edit().putStringSet(belowKey, below).putLong(whenKey, System.currentTimeMillis()).apply();
        int[] values = new int[scores.size()];
        for (int i = 0; i < values.length; i++) values[i] = scores.get(i);
        game.friends(mode, names.toArray(new String[0]), values, passed);
    }

    /** A fonte do jogo so tem maiusculas sem acento, numeros e alguns sinais. */
    static String plain(String s) {
        if (s == null) return "FRIEND";
        s = Normalizer.normalize(s, Normalizer.Form.NFD).toUpperCase(Locale.ROOT).replace('_', ' ')
                .replaceAll("[^A-Z0-9 &+:'!*|</>.-]", "").trim().replaceAll(" +", " ");
        if (s.length() > 14) s = s.substring(0, 14).trim();
        return s.isEmpty() ? "FRIEND" : s;
    }

    private void askConsent() {
        if (consent == null) { connect(false); return; }
        try {
            activity.startIntentSenderForResult(consent.getIntentSender(), CONSENT, null, 0, 0, 0);
        } catch (IntentSender.SendIntentException e) { fail(e); }
    }

    private void invite() {
        PlayGames.getPlayersClient(activity).getCurrentPlayerId().addOnCompleteListener(t -> {
            if (!visible || !on()) return;
            if (!t.isSuccessful()) { fail(t.getException()); return; }
            Intent send = new Intent(Intent.ACTION_SEND).setType("text/plain")
                    .putExtra(Intent.EXTRA_TEXT, activity.getString(game.portuguese() ? R.string.invite_pt : R.string.invite, LINK + Uri.encode(t.getResult())));
            activity.startActivity(Intent.createChooser(send, null));
        });
    }

    private void show(Task<Intent> task, int request) {
        task.addOnCompleteListener(t -> {
            if (!visible || !on()) return;
            try {
                if (t.isSuccessful()) {
                    // O perfil do Google ocupa so a metade de baixo; em pe cabe mais. Ele segue a posicao do jogo.
                    if (request == COMPARE) activity.setRequestedOrientation(ActivityInfo.SCREEN_ORIENTATION_PORTRAIT);
                    activity.startActivityForResult(t.getResult(), request);
                    return;
                }
            } catch (RuntimeException e) {
                Log.w(TAG, "play games", e);
                activity.setRequestedOrientation(ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE);
            }
            Toast.makeText(activity, game.portuguese() ? R.string.play_games_error_pt : R.string.play_games_error, Toast.LENGTH_LONG).show();
        });
    }

    private void fail(Exception e) {
        Log.w(TAG, "play games", e);
        game.friends(Core.FRIENDS_ERROR);
    }
}
