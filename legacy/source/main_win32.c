#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <mmsystem.h>

#define LAYOUT_WIDTH 320
#define LAYOUT_HEIGHT 200
#define NATIVE_SCALE 2
#define SCREEN_WIDTH (LAYOUT_WIDTH * NATIVE_SCALE)
#define SCREEN_HEIGHT (LAYOUT_HEIGHT * NATIVE_SCALE)
#define SCREEN_PIXEL_COUNT (SCREEN_WIDTH * SCREEN_HEIGHT)

/* --- RENDERING DATA --- */
typedef struct {
    int vertex_count;
    int vertex_x[7];
    int vertex_y[7];
    unsigned char color;
} RenderShape;

typedef struct {
    int x0, y0, x1, y1;
    unsigned char color;
} ScreenLine;

typedef struct {
    float position_x, position_y;
    float width;
    int lifetime;
} WaterRipple;

/* --- WIN32 STATE --- */
HWND window_handle;
HDC window_device_context;
BITMAPINFO bitmap_info;
HMIDIOUT midi_output;
int is_midi_available = 0;
static unsigned char screen_buffer[SCREEN_PIXEL_COUNT];
int game_is_running = 1;
int is_music_paused = 0;
int are_sound_effects_paused = 0;
DWORD game_over_input_unlock_time = 0;

/* --- TRANSITIONS --- */
float fade_alpha = 1.0f;
int fade_state = 0;
int pending_game_state = 0;
DWORD round_start_unlock_time = 0;

static void put_native_pixel(int x, int y, unsigned char color) {
    if (x >= 0 && x < SCREEN_WIDTH && y >= 0 && y < SCREEN_HEIGHT) {
        screen_buffer[y * SCREEN_WIDTH + x] = color;
    }
}

static void put_layout_pixel(int x, int y, unsigned char color) {
    int native_x = x * NATIVE_SCALE;
    int native_y = y * NATIVE_SCALE;

    for (int offset_y = 0; offset_y < NATIVE_SCALE; offset_y++) {
        for (int offset_x = 0; offset_x < NATIVE_SCALE; offset_x++) {
            put_native_pixel(native_x + offset_x, native_y + offset_y, color);
        }
    }
}

static void fill_layout_rectangle(int left, int top, int right, int bottom, unsigned char color) {
    int native_left = left * NATIVE_SCALE;
    int native_top = top * NATIVE_SCALE;
    int native_right = right * NATIVE_SCALE;
    int native_bottom = bottom * NATIVE_SCALE;

    if (native_left < 0) native_left = 0;
    if (native_top < 0) native_top = 0;
    if (native_right > SCREEN_WIDTH) native_right = SCREEN_WIDTH;
    if (native_bottom > SCREEN_HEIGHT) native_bottom = SCREEN_HEIGHT;

    if (native_left >= native_right || native_top >= native_bottom) return;

    for (int y = native_top; y < native_bottom; y++) {
        memset(&screen_buffer[y * SCREEN_WIDTH + native_left], color,
               (size_t)(native_right - native_left));
    }
}

/* --- VISUAL FEEDBACK --- */
typedef struct {
    float position_x, position_y;
    float velocity_x, velocity_y;
    int lifetime;
    unsigned char color;
} WaterParticle;

#define MAX_WATER_PARTICLES 30
WaterParticle water_particles[MAX_WATER_PARTICLES];
int screen_shake_remaining_frames = 0;

void spawn_water_splashes(float x, float y, int particle_count) {
    for (int i = 0; i < MAX_WATER_PARTICLES && particle_count > 0; i++) {
        if (water_particles[i].lifetime <= 0) {
            water_particles[i].position_x = x;
            water_particles[i].position_y = y;
            water_particles[i].velocity_x = ((float)(rand() % 50) - 25.0f) * 0.15f;
            water_particles[i].velocity_y = -((float)(rand() % 35) + 12.0f) * 0.1f;
            water_particles[i].lifetime = 15 + (rand() % 10);
            water_particles[i].color = 244;
            particle_count--;
        }
    }
}

void update_and_draw_water_particles() {
    for (int i = 0; i < MAX_WATER_PARTICLES; i++) {
        if (water_particles[i].lifetime > 0) {
            water_particles[i].position_x += water_particles[i].velocity_x;
            water_particles[i].position_y += water_particles[i].velocity_y;
            water_particles[i].velocity_y += 0.35f;
            water_particles[i].lifetime--;

            int px = (int)water_particles[i].position_x;
            int py = (int)water_particles[i].position_y;
            
            for (int dy = 0; dy < 2; dy++) {
                for (int dx = 0; dx < 2; dx++) {
                    int pxx = px + dx;
                    int pyy = py + dy;
                    put_layout_pixel(pxx, pyy, water_particles[i].color);
                }
            }
        }
    }
}
void draw_line(int x0, int y0, int x1, int y1, unsigned char color);
void draw_tutorial();

#define MAX_WATER_RIPPLES 15
WaterRipple water_ripples[MAX_WATER_RIPPLES];

void spawn_water_ripple(float x, float y) {
    for (int i = 0; i < MAX_WATER_RIPPLES; i++) {
        if (water_ripples[i].lifetime <= 0) {
            water_ripples[i].position_x = x;
            water_ripples[i].position_y = y;
            water_ripples[i].width = 2.0f;
            water_ripples[i].lifetime = 20;
            break;
        }
    }
}

void update_and_draw_water_ripples() {
    for (int i = 0; i < MAX_WATER_RIPPLES; i++) {
        if (water_ripples[i].lifetime > 0) {
            water_ripples[i].width += 1.8f;
            water_ripples[i].lifetime--;

            int x = (int)water_ripples[i].position_x;
            int y = (int)water_ripples[i].position_y;
            int w = (int)water_ripples[i].width;

            draw_line(x - w, y, x - (w / 2), y, 244); 
            draw_line(x + (w / 2), y, x + w, y, 244);
            
            if (water_ripples[i].lifetime > 10) {
                draw_line(x - w + 2, y + 2, x + w - 2, y + 2, 243);
            }
        }
    }
}

/* --- CROCODILE HAZARD --- */
typedef struct {
    float position_x, position_y;
    float velocity_x;
    int behavior_state;
    int strike_timer;
    int direction;
} Crocodile;

Crocodile current_crocodile = {0};

void trigger_screen_shake(int frames) {
    screen_shake_remaining_frames = frames;
}

/* --- GAME STATES --- */
typedef enum {
    GAME_STATE_MENU = 0,
    GAME_STATE_PLAYING,
    GAME_STATE_GAME_OVER,
    GAME_STATE_NEW_HIGH_SCORE,
    GAME_STATE_ABOUT
} GameState;

GameState game_state = GAME_STATE_MENU;

/* --- MENU CONFIGURATION --- */
int selected_frog_color = 0;

/* --- HIGH SCORE ENTRY --- */
#define HIGH_SCORE_COUNT 5
#define INITIALS_LENGTH 3
#define HIGH_SCORE_KEYBOARD_ROW_COUNT 4
#define HIGH_SCORE_KEYBOARD_COLUMN_COUNT 7

static const char high_score_keyboard[HIGH_SCORE_KEYBOARD_ROW_COUNT][HIGH_SCORE_KEYBOARD_COLUMN_COUNT + 1] = {
    "ABCDEFG",
    "HIJKLMN",
    "OPQRSTU",
    "VWXYZ&<"
};

char pending_initials[INITIALS_LENGTH + 1] = "A  ";
int initials_cursor_index = 0;      
int keyboard_cursor_column = 0;     
int keyboard_cursor_row = 0;     
int new_high_score_position = -1;
int pending_high_score = 0;

typedef struct {
    char initials[INITIALS_LENGTH + 1];
    int score;
} HighScore;

static const HighScore default_high_scores[HIGH_SCORE_COUNT] = {
    {"ABC", 120},
    {"XYZ", 90},
    {"PRO", 60},
    {"DEV", 30},
    {"DOS", 10}
};

HighScore high_scores[HIGH_SCORE_COUNT];

/* --- GAMEPLAY STATE --- */
#define MAX_SCORE 9999
#define MAX_LIVES 5

int score = 0;
int lives = MAX_LIVES;
int frog_is_alive = 1;
int difficulty_level = 0;

/* --- SCORE FEEDBACK --- */
int score_popup_is_active = 0;
int score_popup_value = 0;
int score_popup_x = 0;
int score_popup_y = 0;
int score_popup_timer = 0;
unsigned char score_popup_color = 252;
int latest_high_score_position = -1;
int high_score_highlight_timer = 0;

/* --- ONBOARDING --- */
int is_tutorial_active = 0;
int has_completed_tutorial = 0;
DWORD tutorial_start_time = 0;
const char *context_hint_text = NULL;
DWORD context_hint_expiration_time = 0;
int has_shown_dragonfly_hint = 0;
int has_shown_balance_hint = 0;

/* --- DRAGONFLY EVENT --- */
int next_dragonfly_score = 40;   
int is_dragonfly_active = 0;
float dragonfly_position_x = 0.0f;
float dragonfly_position_y = 0.0f;
float dragonfly_velocity_x = 0.0f;
float dragonfly_animation_time = 0.0f;
int slow_motion_timer = 0;  

/* --- FROG STATE --- */
float frog_position_x = 160.0f;
float frog_position_y = 127.0f;
float frog_velocity_x = 0.0f;
float frog_velocity_y = 0.0f;
int is_frog_grounded = 1;
int frog_stun_timer = 0;
int frog_facing_direction = 1;
int frog_landing_timer = 0;

/* --- TONGUE STATE --- */
typedef enum {
    TONGUE_TARGET_LOG,
    TONGUE_TARGET_FLY,
    TONGUE_TARGET_DRAGONFLY
} TongueTarget;

int is_tongue_active = 0;
int tongue_animation_timer = 0;
int tongue_target_x = 0;
int tongue_target_y = 0;
int tongue_cooldown_timer = 0;

/* --- LILY PAD PHYSICS --- */
float lily_pad_tilt = 5.0f;
float lily_pad_angular_velocity = 0.0f;
float lily_pad_width = 130.0f;

#define LILY_PAD_RETURN_FORCE 0.032f
#define LILY_PAD_DAMPING 0.90f

/* --- FALLING OBJECTS --- */
typedef struct
{
    float position_x;
    float position_y;
    float speed;
    int is_active;
} FallingObject;

FallingObject current_log;
FallingObject current_fly;
float fly_animation_time = 0.0f;

/* --- POLYGON FILL BUFFERS --- */
static int scanline_left_x[SCREEN_HEIGHT];
static int scanline_right_x[SCREEN_HEIGHT];

static int temporary_vertex_x[15];
static int temporary_vertex_y[15];

/* --- VGA PALETTE --- */
RGBQUAD vga_palette[256];

#define FONT_GLYPH_COUNT 44

static const unsigned char small_font[FONT_GLYPH_COUNT][5] = {
    {0x07, 0x05, 0x05, 0x05, 0x07}, /* 0 */
    {0x02, 0x02, 0x02, 0x02, 0x02}, /* 1 */
    {0x07, 0x01, 0x07, 0x04, 0x07}, /* 2 */
    {0x07, 0x01, 0x07, 0x01, 0x07}, /* 3 */
    {0x05, 0x05, 0x07, 0x01, 0x01}, /* 4 */
    {0x07, 0x04, 0x07, 0x01, 0x07}, /* 5 */
    {0x07, 0x04, 0x07, 0x05, 0x07}, /* 6 */
    {0x07, 0x01, 0x01, 0x01, 0x01}, /* 7 */
    {0x07, 0x05, 0x07, 0x05, 0x07}, /* 8 */
    {0x07, 0x05, 0x07, 0x01, 0x07}, /* 9 */
    /* A-Z occupy indices 10 through 35. */
    {0x02, 0x05, 0x07, 0x05, 0x05}, /* A (10) */
    {0x06, 0x05, 0x06, 0x05, 0x06}, /* B (11) */
    {0x03, 0x04, 0x04, 0x04, 0x03}, /* C (12) */
    {0x06, 0x05, 0x05, 0x05, 0x06}, /* D (13) */
    {0x07, 0x04, 0x06, 0x04, 0x07}, /* E (14) */
    {0x07, 0x04, 0x06, 0x04, 0x04}, /* F (15) */
    {0x03, 0x04, 0x05, 0x05, 0x03}, /* G (16) */
    {0x05, 0x05, 0x07, 0x05, 0x05}, /* H (17) */
    {0x07, 0x02, 0x02, 0x02, 0x07}, /* I (18) */
    {0x01, 0x01, 0x01, 0x05, 0x02}, /* J (19) */
    {0x05, 0x05, 0x06, 0x05, 0x05}, /* K (20) */
    {0x04, 0x04, 0x04, 0x04, 0x07}, /* L (21) */
    {0x05, 0x07, 0x05, 0x05, 0x05}, /* M (22) */
    {0x05, 0x07, 0x05, 0x05, 0x05}, /* N (23) */
    {0x02, 0x05, 0x05, 0x05, 0x02}, /* O (24) */
    {0x06, 0x05, 0x06, 0x04, 0x04}, /* P (25) */
    {0x02, 0x05, 0x05, 0x06, 0x03}, /* Q (26) */
    {0x06, 0x05, 0x06, 0x05, 0x05}, /* R (27) */
    {0x03, 0x04, 0x02, 0x01, 0x06}, /* S (28) */
    {0x07, 0x02, 0x02, 0x02, 0x02}, /* T (29) */
    {0x05, 0x05, 0x05, 0x05, 0x02}, /* U (30) */
    {0x05, 0x05, 0x05, 0x02, 0x02}, /* V (31) */
    {0x05, 0x05, 0x05, 0x07, 0x05}, /* W (32) */
    {0x05, 0x05, 0x02, 0x05, 0x05}, /* X (33) */
    {0x05, 0x05, 0x02, 0x02, 0x02}, /* Y (34) */
    {0x07, 0x01, 0x02, 0x04, 0x07}, /* Z (35) */
    {0x02, 0x05, 0x02, 0x05, 0x06}, /* & (36) */
    {0x02, 0x02, 0x07, 0x02, 0x02}, /* + (37) */
    {0x00, 0x02, 0x00, 0x02, 0x00}, /* : (38) */
    {0x02, 0x02, 0x00, 0x00, 0x00}, /* ' (39) */
    {0x02, 0x02, 0x02, 0x00, 0x02}, /* ! (40) */
    {0x00, 0x05, 0x02, 0x05, 0x00}, /* * (41) */
    {0x02, 0x02, 0x02, 0x02, 0x02}, /* | (42) */
    {0x01, 0x02, 0x04, 0x02, 0x01}  /* < (43) */
};

static const unsigned char font_5x7[FONT_GLYPH_COUNT][7] = {
    {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E},
    {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E},
    {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F},
    {0x0E, 0x11, 0x01, 0x06, 0x01, 0x11, 0x0E},
    {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02},
    {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E},
    {0x0E, 0x10, 0x1E, 0x11, 0x11, 0x11, 0x0E},
    {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08},
    {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E},
    {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x11, 0x0E},
    {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11},
    {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E},
    {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E},
    {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E},
    {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F},
    {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10},
    {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F},
    {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11},
    {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E},
    {0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C},
    {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11},
    {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F},
    {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11},
    {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11},
    {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E},
    {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10},
    {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D},
    {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11},
    {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E},
    {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04},
    {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E},
    {0x11, 0x11, 0x11, 0x11, 0x0A, 0x0A, 0x04},
    {0x11, 0x11, 0x11, 0x15, 0x15, 0x1B, 0x11},
    {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11},
    {0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04},
    {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F},
    {0x0C, 0x12, 0x12, 0x0C, 0x15, 0x12, 0x0D}, /* & */
    {0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00}, /* + */
    {0x00, 0x04, 0x04, 0x00, 0x04, 0x04, 0x00}, /* : */
    {0x04, 0x04, 0x08, 0x00, 0x00, 0x00, 0x00}, /* ' */
    {0x04, 0x04, 0x04, 0x04, 0x00, 0x04, 0x00}, /* ! */
    {0x00, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x00}, /* * */
    {0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}, /* | */
    {0x02, 0x04, 0x08, 0x10, 0x08, 0x04, 0x02}  /* < */
};

/* --- AUDIO --- */
unsigned char buzz_sound_buffer[11025 * 2 + 44];
int is_buzz_sound_playing = 0;

void prepare_buzz_sound() {
    int sample_rate = 11025;
    
    buzz_sound_buffer[0] = 'R'; buzz_sound_buffer[1] = 'I'; buzz_sound_buffer[2] = 'F'; buzz_sound_buffer[3] = 'F';
    int riff_chunk_size = 11025 * 2 + 36;
    memcpy(&buzz_sound_buffer[4], &riff_chunk_size, 4);
    buzz_sound_buffer[8] = 'W'; buzz_sound_buffer[9] = 'A'; buzz_sound_buffer[10] = 'V'; buzz_sound_buffer[11] = 'E';
    buzz_sound_buffer[12] = 'f'; buzz_sound_buffer[13] = 'm'; buzz_sound_buffer[14] = 't'; buzz_sound_buffer[15] = ' ';
    int format_chunk_size = 16; memcpy(&buzz_sound_buffer[16], &format_chunk_size, 4);
    short audio_format = 1; memcpy(&buzz_sound_buffer[20], &audio_format, 2);
    short channel_count = 1; memcpy(&buzz_sound_buffer[22], &channel_count, 2);
    memcpy(&buzz_sound_buffer[24], &sample_rate, 4);
    memcpy(&buzz_sound_buffer[28], &sample_rate, 4);
    short block_alignment = 1; memcpy(&buzz_sound_buffer[32], &block_alignment, 2);
    short bits_per_sample = 8; memcpy(&buzz_sound_buffer[34], &bits_per_sample, 2);
    buzz_sound_buffer[36] = 'd'; buzz_sound_buffer[37] = 'a'; buzz_sound_buffer[38] = 't'; buzz_sound_buffer[39] = 'a';
    int data_chunk_size = 11025 * 2;
    memcpy(&buzz_sound_buffer[40], &data_chunk_size, 4);
    
    unsigned char* samples = buzz_sound_buffer + 44;

    for (int i = 0; i < data_chunk_size; i++) {
        float time_seconds = (float)i / sample_rate;
        float wing_beat = 0.5f + 0.5f * sinf(time_seconds * 450.0f);
        float flight_variation = 0.3f + 0.7f * (0.5f + 0.5f * sinf(time_seconds * 4.0f));
        float noise = ((float)(rand() % 1000) / 500.0f) - 1.0f;
        float buzz_sample = noise * wing_beat * flight_variation;
        samples[i] = (unsigned char)(127.0f + buzz_sample * 3.0f);
    }
}

void play_croak_sound() {
    if (!is_midi_available) return;
    midiOutShortMsg(midi_output, 0x7F4A99); 
    midiOutShortMsg(midi_output, 0x7F3299); 
}

void initialize_synthesizer() {
    MMRESULT open_result = midiOutOpen(&midi_output, MIDI_MAPPER, 0, 0, CALLBACK_NULL);
    is_midi_available = (open_result == MMSYSERR_NOERROR);

    if (is_midi_available) {
        midiOutShortMsg(midi_output, 0x0069C0);
    }
}

void play_banjo_note(int note) {
    if (!is_midi_available) return;
    DWORD midi_message = 0x90 | (note << 8) | (0x40 << 16);
    midiOutShortMsg(midi_output, midi_message);
}

void stop_banjo_note(int note) {
    if (!is_midi_available) return;
    DWORD midi_message = 0x80 | (note << 8);
    midiOutShortMsg(midi_output, midi_message);
}

void start_buzz_sound() {
    if (are_sound_effects_paused || is_buzz_sound_playing) return;

    is_buzz_sound_playing = PlaySound((LPCSTR)buzz_sound_buffer, NULL,
                                      SND_MEMORY | SND_ASYNC | SND_LOOP) != FALSE;
}

void stop_buzz_sound() {
    if (!is_buzz_sound_playing) return;

    PlaySound(NULL, NULL, 0);
    is_buzz_sound_playing = 0;
}

void play_hit_sound() {
    if (are_sound_effects_paused || !is_midi_available) return;

    midiOutShortMsg(midi_output, 0x007FC2); 
    midiOutShortMsg(midi_output, 0x7F2092); 
    midiOutShortMsg(midi_output, 0x7F2999); 
}

void play_collect_sound(int use_rare_collect_sound) {
    if (are_sound_effects_paused || !is_midi_available) return;

    /* The rare collect uses the brighter two-note arpeggio. */
    midiOutShortMsg(midi_output, 0x007FC2);
    midiOutShortMsg(midi_output, use_rare_collect_sound ? 0x7F4C92 : 0x7F3C92);
    midiOutShortMsg(midi_output, use_rare_collect_sound ? 0x7F5892 : 0x7F4092);
}

/* --- MUSIC SEQUENCER --- */
typedef struct {
    int note;         
    int duration_ms; 
} MusicNote;

typedef struct {
    MusicNote* notes;
    int note_count;
} MusicTrack;

MusicNote turkey_melody[] = {
    {55, 150}, {57, 150}, 
    {59, 150}, {59, 150}, {59, 150}, {57, 150}, {55, 150}, {55, 150}, {55, 300},
    {55, 150}, {59, 150}, {62, 150}, {62, 150}, {62, 300}, {64, 300},
    {62, 150}, {62, 150}, {59, 150}, {55, 150}, {57, 150}, {57, 150}, {52, 300},
    {55, 150}, {55, 150}, {57, 150}, {59, 150}, {55, 600}, {0, 450}
};

MusicNote susana_melody[] = {
    {50, 150}, {52, 150}, {55, 300}, {55, 150}, {57, 150}, {55, 300}, {52, 150}, {48, 150}, 
    {50, 300}, {52, 300}, {52, 150}, {50, 150}, {48, 150}, {50, 450}, {0, 150},
    {50, 150}, {52, 150}, {55, 300}, {55, 150}, {57, 150}, {55, 300}, {52, 150}, {48, 150}, 
    {50, 300}, {52, 300}, {52, 150}, {50, 150}, {50, 150}, {48, 600}, {0, 300},
    {53, 300}, {53, 300}, {57, 600}, {57, 300}, {55, 300}, {55, 300}, {52, 300}, {48, 300}, 
    {50, 600}, {0, 150},
    {50, 150}, {52, 150}, {55, 300}, {55, 150}, {57, 150}, {55, 300}, {52, 150}, {48, 150}, 
    {50, 300}, {52, 300}, {52, 150}, {50, 150}, {50, 150}, {48, 600}, {0, 600}
};

MusicNote original_banjo_melody[] = {
    {43, 150}, {47, 150}, {50, 150}, {55, 150}, {50, 150}, {47, 150}, {43, 300}, {0, 150},
    {43, 150}, {45, 150}, {47, 150}, {50, 150}, {47, 150}, {45, 150}, {43, 300}, {0, 150},
    {50, 150}, {52, 150}, {55, 150}, {59, 150}, {55, 150}, {52, 150}, {50, 300}, {0, 150},
    {47, 150}, {50, 150}, {52, 150}, {50, 150}, {47, 150}, {45, 150}, {43, 300}, {0, 150},
    {43, 150}, {47, 150}, {50, 150}, {55, 150}, {59, 150}, {55, 150}, {50, 150}, {47, 150},
    {45, 150}, {48, 150}, {52, 150}, {57, 150}, {52, 150}, {48, 150}, {45, 300}, {0, 150},
    {50, 150}, {55, 150}, {59, 150}, {62, 150}, {59, 150}, {55, 150}, {50, 300}, {0, 150},
    {47, 150}, {45, 150}, {43, 150}, {47, 150}, {50, 150}, {47, 150}, {43, 600}, {0, 450}
};

MusicNote bluegrass_melody[] = {
    {43, 150}, {47, 150}, {50, 150}, {47, 150}, {55, 150}, {50, 150}, {47, 150}, {50, 150},
    {43, 150}, {47, 150}, {50, 150}, {47, 150}, {52, 150}, {50, 150}, {47, 150}, {45, 150},
    {48, 150}, {52, 150}, {55, 150}, {52, 150}, {60, 150}, {55, 150}, {52, 150}, {55, 150},
    {43, 150}, {47, 150}, {50, 150}, {47, 150}, {55, 150}, {50, 150}, {47, 150}, {50, 150},
    {31, 300}, {43, 300}, {38, 300}, {43, 300}, {31, 600}, {0, 600}
};

MusicTrack game_playlist[] = {
    {turkey_melody, sizeof(turkey_melody) / sizeof(MusicNote)},
    {original_banjo_melody, sizeof(original_banjo_melody) / sizeof(MusicNote)},
    {susana_melody, sizeof(susana_melody) / sizeof(MusicNote)},
    {bluegrass_melody, sizeof(bluegrass_melody) / sizeof(MusicNote)}
};

int music_track_count = sizeof(game_playlist) / sizeof(MusicTrack);
int current_music_index = 0;         
int current_note_index = 0;    
DWORD next_note_time = 0;
int playing_note = 0;

void update_music() {
    if (is_music_paused) return;

    DWORD current_time = GetTickCount();

    if (current_time >= next_note_time) {
        if (playing_note > 0) {
            stop_banjo_note(playing_note); 
        }

        MusicTrack current_track = game_playlist[current_music_index];
        int source_note = current_track.notes[current_note_index].note;
        int transposed_note = (source_note > 0) ? source_note + 5 : 0;
        int duration_ms = current_track.notes[current_note_index].duration_ms;

        if (transposed_note > 0) {
            play_banjo_note(transposed_note);
            playing_note = transposed_note;
        } else {
            playing_note = 0;
        }

        next_note_time = current_time + duration_ms;
        current_note_index++;

        if (current_note_index >= current_track.note_count) {
            current_note_index = 0; 
            current_music_index++;        
            if (current_music_index >= music_track_count) {
                current_music_index = 0;
            }
        }
    }
}

/* --- PALETTE AND TEXT --- */
void set_vga_color(int palette_index, int r, int g, int b) {
    if (r < 0) r = 0;
    if (r > 63) r = 63;
    if (g < 0) g = 0;
    if (g > 63) g = 63;
    if (b < 0) b = 0;
    if (b > 63) b = 63;

    unsigned char red   = (unsigned char)((r * 255) / 63);
    unsigned char green = (unsigned char)((g * 255) / 63);
    unsigned char blue  = (unsigned char)((b * 255) / 63);

    if (palette_index >= 225 && palette_index <= 228) {
        red   = (unsigned char)(red * 1.25 > 255 ? 255 : red * 1.25);
        blue  = (unsigned char)(blue * 1.15 > 255 ? 255 : blue * 1.15);
        green = (unsigned char)(green * 0.6);
    }

    vga_palette[palette_index].rgbRed   = red;
    vga_palette[palette_index].rgbGreen = green;
    vga_palette[palette_index].rgbBlue  = blue;
    vga_palette[palette_index].rgbReserved = 0;
}

void request_state_change(GameState new_state) {
    if (fade_state == 0) {
        pending_game_state = new_state;
        fade_state = 1;
    }
}

void configure_palette() {
    int i;
    for (i = 0; i < 256; i++) {
        set_vga_color(i, 0, 0, 0);
    }
    
    set_vga_color(1, 63, 63, 63);
    set_vga_color(2, 20, 20, 20);

    /* Moon */
    set_vga_color(131, 35, 40, 50);
    set_vga_color(132, 40, 45, 50);
    set_vga_color(133, 50, 55, 63);

    set_vga_color(200, 48, 32, 16);
    set_vga_color(201, 38, 24, 11);
    set_vga_color(202, 30, 18, 8);
    set_vga_color(203, 22, 13, 5);

    set_vga_color(204, 12, 45, 15);
    set_vga_color(205, 8,  32, 10);
    set_vga_color(206, 4,  20, 6);
    set_vga_color(207, 35, 55, 20);
    
    /* Sky and water */
    set_vga_color(239, 60, 15, 25);
    set_vga_color(240, 0,  4,  12);
    set_vga_color(241, 0,  8,  22);
    set_vga_color(242, 0, 13,  32);
    set_vga_color(243, 0, 19,  44);
    set_vga_color(244, 2, 26, 55);

    /* Lotus pinks */
    set_vga_color(215, 63, 30, 50);
    set_vga_color(216, 52, 18, 42);
    set_vga_color(217, 38, 8,  30);
    
    /* Lily pad */
    set_vga_color(220, 25, 42, 18);
    set_vga_color(221, 20, 35, 15);
    set_vga_color(222, 15, 28, 12);
    set_vga_color(223, 10, 22, 8);
    set_vga_color(245, 20, 48, 10);
    set_vga_color(246, 5, 30, 5);

    /* Pink frog */
    set_vga_color(225, 55, 10, 45);
    set_vga_color(226, 42, 5, 32);
    set_vga_color(227, 25, 0, 18);
    set_vga_color(228, 60, 30, 50);
    
    /* Green frog and crocodile */
    set_vga_color(230, 10, 55, 20);
    set_vga_color(231, 5, 42, 15);
    set_vga_color(232, 0, 25, 8);
    set_vga_color(233, 35, 50, 15);
    
    /* Log */
    set_vga_color(235, 55, 35, 15);
    set_vga_color(236, 45, 25, 10);
    set_vga_color(237, 35, 15, 5);
    set_vga_color(238, 25, 10, 5);
    
    /* UI and effects */
    set_vga_color(249, 60, 10, 40);
    set_vga_color(251, 63, 63, 10);
    set_vga_color(252, 10, 60, 10);
}

int get_font_glyph_index(char character) {
    if (character >= '0' && character <= '9') return character - '0';
    if (character >= 'A' && character <= 'Z') return 10 + (character - 'A');
    if (character >= 'a' && character <= 'z') return 10 + (character - 'a');

    switch (character) {
        case '&': return 36;
        case '+': return 37;
        case ':': return 38;
        case '\'': return 39;
        case '!': return 40;
        case '*': return 41;
        case '|': return 42;
        case '<': return 43;
        default: return -1;
    }
}

void draw_glyph(int x, int y, char character, unsigned char color) {
    int idx = get_font_glyph_index(character);

    if (idx < 0 || idx >= FONT_GLYPH_COUNT) return;

    int row, col;
    for (row = 0; row < 5; row++) {
        unsigned char glyph_row_bits = small_font[idx][row];
        for (col = 0; col < 3; col++) {
            if ((glyph_row_bits >> (2 - col)) & 1) {
                int pixel_x = x + col, pixel_y = y + row;
                put_layout_pixel(pixel_x, pixel_y, color);
            }
        }
    }
}

void draw_text(int x, int y, const char *str, unsigned char color) {
    int i = 0;
    while (str[i] != '\0') {
        draw_glyph(x + (i * 6), y, str[i], color);
        i++;
    }
}

void draw_glyph_5x7(int x, int y, char character, unsigned char color) {
    int idx = get_font_glyph_index(character);

    if (idx < 0 || idx >= FONT_GLYPH_COUNT) return;

    int row, col;
    for (row = 0; row < 7; row++) {
        unsigned char glyph_row_bits = font_5x7[idx][row];
        for (col = 0; col < 5; col++) {
            if ((glyph_row_bits >> (4 - col)) & 1) {
                int pixel_x = x + col, pixel_y = y + row;
                put_layout_pixel(pixel_x, pixel_y, color);
            }
        }
    }
}

void draw_text_5x7(int x, int y, const char *str, unsigned char color) {
    int i = 0;
    while (str[i] != '\0') {
        draw_glyph_5x7(x + (i * 6), y, str[i], color);
        i++;
    }
}

void draw_centered_text_5x7(int y, const char *text, unsigned char color) {
    int text_width = (int)strlen(text) * 6;
    draw_text_5x7((LAYOUT_WIDTH - text_width) / 2, y, text, color);
}

void show_score_popup(int score_value, int x, int y, unsigned char color) {
    score_popup_is_active = 1;
    score_popup_value = score_value;
    score_popup_x = x;
    score_popup_y = y;
    score_popup_color = color;
    score_popup_timer = 28;
}

void update_and_draw_score_popup() {
    if (!score_popup_is_active) return;

    char score_text[8];
    sprintf(score_text, "+%d", score_popup_value);
    draw_text_5x7(score_popup_x, score_popup_y - (28 - score_popup_timer) / 3,
                   score_text, score_popup_color);

    score_popup_timer--;
    if (score_popup_timer <= 0) score_popup_is_active = 0;
}



/* --- PERSISTENCE AND LIFECYCLE --- */
int is_valid_initial_character(char character) {
    return (character >= 'A' && character <= 'Z') || character == '&';
}

int are_high_scores_valid(const HighScore *scores) {
    for (int score_index = 0; score_index < HIGH_SCORE_COUNT; score_index++) {
        const HighScore *entry = &scores[score_index];

        if (entry->score < 0 || entry->score > MAX_SCORE) return 0;
        if (entry->initials[INITIALS_LENGTH] != '\0') return 0;

        for (int character_index = 0; character_index < INITIALS_LENGTH; character_index++) {
            if (!is_valid_initial_character(entry->initials[character_index])) return 0;
        }

        if (score_index > 0 && scores[score_index - 1].score < entry->score) return 0;
    }

    return 1;
}

void load_high_scores() {
    memcpy(high_scores, default_high_scores, sizeof(high_scores));

    FILE *file = fopen("ranking.dat", "rb");
    if (file == NULL) return;

    HighScore loaded_high_scores[HIGH_SCORE_COUNT];
    size_t entries_read = fread(loaded_high_scores, sizeof(HighScore), HIGH_SCORE_COUNT, file);
    int trailing_byte = fgetc(file);
    int read_error = ferror(file);
    fclose(file);

    if (entries_read == HIGH_SCORE_COUNT && trailing_byte == EOF && read_error == 0 &&
        are_high_scores_valid(loaded_high_scores)) {
        memcpy(high_scores, loaded_high_scores, sizeof(high_scores));
    }
}

void save_high_scores() {
    const char *temporary_path = "ranking.tmp";
    FILE *file = fopen(temporary_path, "wb");
    if (file == NULL) return;

    size_t entries_written = fwrite(high_scores, sizeof(HighScore), HIGH_SCORE_COUNT, file);
    int flush_result = fflush(file);
    int close_result = fclose(file);

    if (entries_written == HIGH_SCORE_COUNT && flush_result == 0 && close_result == 0) {
        if (!MoveFileExA(temporary_path, "ranking.dat",
                         MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            remove(temporary_path);
        }
    } else {
        remove(temporary_path);
    }
}

void initialize_game() {
    configure_palette();
    srand((unsigned int)time(NULL));

    load_high_scores();

    current_log.position_x = 220;
    current_log.position_y = 20;
    current_log.speed = 2.8f;
    current_log.is_active = 1;
    
    current_fly.position_x = 200;
    current_fly.position_y = 40;
    current_fly.speed = 2.0f;
    current_fly.is_active = 1;

    initialize_synthesizer();
    prepare_buzz_sound();
    start_buzz_sound();
}

void shutdown_game() {
    stop_buzz_sound();
    if (playing_note > 0) {
        stop_banjo_note(playing_note);
    }
    save_high_scores();
    if (is_midi_available) {
        midiOutReset(midi_output);
        midiOutClose(midi_output);
        is_midi_available = 0;
    }
}

/* --- RASTERIZATION --- */
void draw_polygon(int *vertex_x, int *vertex_y, int vertex_count, unsigned char color) {
    int min_y = SCREEN_HEIGHT, max_y = -1, i, y;
    for (i = 0; i < vertex_count; i++) {
        int native_y = vertex_y[i] * NATIVE_SCALE;
        if (native_y < min_y) min_y = native_y;
        if (native_y > max_y) max_y = native_y;
    }
    if (min_y < 0) min_y = 0;
    if (max_y >= SCREEN_HEIGHT) max_y = SCREEN_HEIGHT - 1;
    if (min_y > max_y) return;

    for (y = min_y; y <= max_y; y++) {
        scanline_left_x[y] = SCREEN_WIDTH;
        scanline_right_x[y] = -1;
    }

    for (i = 0; i < vertex_count; i++) {
        int next = (i + 1) % vertex_count;
        int x1 = vertex_x[i] * NATIVE_SCALE;
        int y1 = vertex_y[i] * NATIVE_SCALE;
        int x2 = vertex_x[next] * NATIVE_SCALE;
        int y2 = vertex_y[next] * NATIVE_SCALE;
        if (y1 == y2) continue;
        if (y1 > y2) {
            int swap_x = x1; x1 = x2; x2 = swap_x;
            int swap_y = y1; y1 = y2; y2 = swap_y;
        }
        for (y = y1; y <= y2; y++) {
            if (y >= 0 && y < SCREEN_HEIGHT) {
                int x = x1 + (x2 - x1) * (y - y1) / (y2 - y1);
                if (x < scanline_left_x[y]) scanline_left_x[y] = x;
                if (x > scanline_right_x[y]) scanline_right_x[y] = x;
            }
        }
    }

    for (y = min_y; y <= max_y; y++) {
        int xs = scanline_left_x[y], xe = scanline_right_x[y];
        if (xs < 0) xs = 0;
        if (xe >= SCREEN_WIDTH) xe = SCREEN_WIDTH - 1;
        for (i = xs; i <= xe; i++)
            screen_buffer[y * SCREEN_WIDTH + i] = color;
    }
}

static void draw_native_line(int x0, int y0, int x1, int y1, unsigned char color) {
    int dx = abs(x1 - x0), step_x = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), step_y = y0 < y1 ? 1 : -1;
    int err = dx + dy, e2;

    while (1) {
        put_native_pixel(x0, y0, color);
        if (x0 == x1 && y0 == y1) break;
        e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += step_x; }
        if (e2 <= dx) { err += dx; y0 += step_y; }
    }
}

void draw_line(int x0, int y0, int x1, int y1, unsigned char color) {
    int native_x0 = x0 * NATIVE_SCALE;
    int native_y0 = y0 * NATIVE_SCALE;
    int native_x1 = x1 * NATIVE_SCALE;
    int native_y1 = y1 * NATIVE_SCALE;

    for (int offset_y = 0; offset_y < NATIVE_SCALE; offset_y++) {
        for (int offset_x = 0; offset_x < NATIVE_SCALE; offset_x++) {
            draw_native_line(native_x0 + offset_x, native_y0 + offset_y,
                             native_x1 + offset_x, native_y1 + offset_y, color);
        }
    }
}

/* --- GAMEPLAY UPDATE --- */
int calculate_difficulty_level(int points) {
    if (points >= 400) return 4; /* insane */
    if (points >= 200) return 3; /* very hard */
    if (points >= 100) return 2; /* hard */
    if (points >= 50)  return 1; /* normal */
    return 0;                    /* easy */
}

void add_score(int points) {
    if (points <= 0 || score >= MAX_SCORE) return;

    if (points > MAX_SCORE - score) {
        score = MAX_SCORE;
    } else {
        score += points;
    }
}

void update_difficulty() {
    difficulty_level = calculate_difficulty_level(score);

    /* Each tier raises the minimum speed; collisions can still add more. */
    float minimum_log_speed = 2.8f + 0.45f * difficulty_level;
    if (current_log.speed < minimum_log_speed)
        current_log.speed = minimum_log_speed;

    float fly_speed = 2.0f + 0.25f * difficulty_level;
    if (fabsf(current_fly.speed) < fly_speed)
        current_fly.speed = (current_fly.speed < 0.0f) ? -fly_speed : fly_speed;
}

void update_tongue() {
    if (is_tongue_active) {
        tongue_animation_timer--;
        if (tongue_animation_timer <= 0) is_tongue_active = 0;
    }
    if (tongue_cooldown_timer > 0) tongue_cooldown_timer--;
}

void update_fly() {
    if (!current_fly.is_active) return;

    fly_animation_time += 0.15f;
    current_fly.position_x += current_fly.speed;
    current_fly.position_y += (float)(sinf(fly_animation_time) * 0.6f);
    if (current_fly.position_x < 10 || current_fly.position_x > 310)
        current_fly.speed = -current_fly.speed;
}

void show_context_hint(const char *text, DWORD duration_ms) {
    context_hint_text = text;
    context_hint_expiration_time = GetTickCount() + duration_ms;
}

void update_tutorial() {
    if (!is_tutorial_active) return;

    if (GetTickCount() - tutorial_start_time >= 6000) {
        is_tutorial_active = 0;
        has_completed_tutorial = 1;
        show_context_hint("CATCH FLIES SCORE HEART", 2600);
    }
}

void update_game() {
    update_tutorial();

    if (GetTickCount() < round_start_unlock_time) {
        lily_pad_tilt *= 0.95f;
        lily_pad_angular_velocity = 0.0f;
        return; 
    }

    update_difficulty();

    /* The frog sets equilibrium; the spring preserves external impacts. */
    float equilibrium_tilt = is_frog_grounded ? (frog_position_x - 160.0f) * 0.035f : 0.0f;
    lily_pad_angular_velocity += (equilibrium_tilt - lily_pad_tilt) * LILY_PAD_RETURN_FORCE;
    lily_pad_tilt += lily_pad_angular_velocity;
    lily_pad_angular_velocity *= LILY_PAD_DAMPING;

    if (lily_pad_tilt > 12.0f) lily_pad_tilt = 12.0f;
    if (lily_pad_tilt < -12.0f) lily_pad_tilt = -12.0f;

    float tilt_factor_y = lily_pad_tilt * 0.06f;
    int frog_lily_pad_height = 142 + (int)((frog_position_x - 160) * tilt_factor_y);

    if (!is_frog_grounded) {
        /* Fast ascent with a gradually heavier descent. */
        frog_velocity_y += 0.62f;
        frog_position_x += frog_velocity_x;
        frog_position_y += frog_velocity_y;
        if (frog_velocity_y > 0 && frog_position_y >= frog_lily_pad_height) {
            frog_position_y = (float)frog_lily_pad_height;
            is_frog_grounded = 1;
            frog_velocity_y = 0;
            frog_velocity_x = 0;
            frog_landing_timer = 5;
            lily_pad_angular_velocity += (frog_position_x - 160.0f) * 0.020f;
            spawn_water_splashes(frog_position_x, frog_position_y, 6);
            spawn_water_ripple(frog_position_x, frog_position_y + 8);
        }
    } else {
        frog_position_y = (float)frog_lily_pad_height;
        frog_position_x += lily_pad_tilt * 0.04f;
    }

    if (frog_stun_timer > 0) frog_stun_timer--;
    if (frog_landing_timer > 0) frog_landing_timer--;
    
    update_tongue();

    int left_lily_pad_limit = 160 - (int)(lily_pad_width / 2) + 15;
    int right_lily_pad_limit = 160 + (int)(lily_pad_width / 2) - 15;
    if (frog_position_x < left_lily_pad_limit) frog_position_x = (float)left_lily_pad_limit;
    if (frog_position_x > right_lily_pad_limit) frog_position_x = (float)right_lily_pad_limit;

    update_fly();

    /* --- DRAGONFLY LOGIC --- */
    if (!is_dragonfly_active && score >= next_dragonfly_score) {
        is_dragonfly_active = 1;
        next_dragonfly_score += 50 + (rand() % 30) - difficulty_level * 4;
        dragonfly_position_x = (rand() % 2 == 0) ? -20.0f : 340.0f;
        dragonfly_velocity_x = (dragonfly_position_x < 0) ? 3.8f : -3.8f;
        dragonfly_position_y = (float)(15 + (rand() % 30));
        if (!has_shown_dragonfly_hint) {
            has_shown_dragonfly_hint = 1;
            show_context_hint("DRAGONFLY THIRTY SLOW MO", 2800);
        }
    }

    if (is_dragonfly_active) {
        dragonfly_animation_time += 0.25f;
        dragonfly_position_x += dragonfly_velocity_x;
        dragonfly_position_y += (float)(sinf(dragonfly_animation_time) * 2.5f);
        
        if (dragonfly_position_x < -40 || dragonfly_position_x > 360) {
            is_dragonfly_active = 0;
        }
    }

    if (slow_motion_timer > 0) slow_motion_timer--;

    /* The opening tutorial lets the player practice without hazards. */
    if (current_log.is_active && !is_tutorial_active) {
        float effective_speed = (slow_motion_timer > 0) ? (current_log.speed * 0.35f) : current_log.speed;
        current_log.position_y += effective_speed;
        int log_lily_pad_height = 142 + (int)((current_log.position_x - 160) * tilt_factor_y);

        if (current_log.position_y >= frog_position_y - 15 && current_log.position_y <= frog_position_y) {
            if (frog_position_x >= (current_log.position_x - 45 - 6) && frog_position_x <= (current_log.position_x + 8 + 6)) {
                slow_motion_timer = 0;
                is_dragonfly_active = 0;

                frog_stun_timer = 90 + difficulty_level * 8;
                trigger_screen_shake(12);
                spawn_water_splashes(frog_position_x, frog_position_y, 10);
                current_log.position_x = (float)(80 + (rand() % 160));
                current_log.position_y = 0;
                play_hit_sound();
                lives--;
                if (lives <= 0) frog_is_alive = 0;
            }
        }
        if (current_log.position_y >= log_lily_pad_height - 4 && current_log.position_y <= log_lily_pad_height + 4) {
            if (current_log.position_x >= 160 - (lily_pad_width / 2) && current_log.position_x <= 160 + (lily_pad_width / 2)) {
                lily_pad_angular_velocity += (current_log.position_x - 160.0f) * 0.05f;
                current_log.position_x = (float)(80 + (rand() % 160));
                current_log.position_y = 0;
                current_log.speed += 0.25f;
                play_hit_sound();
            }
        }
        if (current_log.position_y > 185) {
            spawn_water_splashes(current_log.position_x, 180, 8);
            spawn_water_ripple(current_log.position_x, 180);
            current_log.position_x = (float)(80 + (rand() % 160));
            current_log.position_y = 0;
            play_hit_sound();
        }
    }

    if (!is_tutorial_active && !has_shown_balance_hint &&
        (lily_pad_tilt >= 8.0f || lily_pad_tilt <= -8.0f)) {
        has_shown_balance_hint = 1;
        show_context_hint("KEEP LILLYPAD BALANCED", 2200);
    }

    if (is_frog_grounded && (lily_pad_tilt >= 11.5f || lily_pad_tilt <= -11.5f)) {
        slow_motion_timer = 0;
        is_dragonfly_active = 0;

        trigger_screen_shake(18);
        spawn_water_splashes(frog_position_x, frog_position_y, 16);
        lives--; 
        if (lives <= 0) {
            frog_is_alive = 0;
        } else {
            lily_pad_tilt = 0.0f;
            lily_pad_angular_velocity = 0.0f;
            frog_position_x = 150.0f;
            frog_position_y = 127.0f;
            frog_velocity_x = 0.0f;
            frog_velocity_y = 0.0f;
            is_frog_grounded = 1;
            frog_stun_timer = 50; 
            current_log.position_y = -50; 
        }
    }

    /* --- CROCODILE LOGIC --- */
    if (!is_tutorial_active && current_crocodile.behavior_state == 0 && score >= 100) {
        int crocodile_spawn_chance = 400 - difficulty_level * 60;
        if (crocodile_spawn_chance < 130) crocodile_spawn_chance = 130;
        if (rand() % crocodile_spawn_chance == 0) {
            current_crocodile.behavior_state = 1;
            current_crocodile.direction = (rand() % 2 == 0) ? 1 : -1;
            current_crocodile.position_x = (current_crocodile.direction == 1) ? -30.0f : 350.0f;
            current_crocodile.position_y = 145.0f; 
            current_crocodile.velocity_x = (2.2f + difficulty_level * 0.20f) * current_crocodile.direction;
        }
    } else if (current_crocodile.behavior_state == 1) {
        current_crocodile.position_x += current_crocodile.velocity_x;
        if ((current_crocodile.direction == 1 && current_crocodile.position_x >= 100) || 
            (current_crocodile.direction == -1 && current_crocodile.position_x <= 220)) {
            current_crocodile.behavior_state = 2;
            current_crocodile.strike_timer = 40; 
        }
        if (rand() % 8 == 0) spawn_water_ripple(current_crocodile.position_x, current_crocodile.position_y + 4);
    } else if (current_crocodile.behavior_state == 2) {
        current_crocodile.strike_timer--;
        
        if (current_crocodile.strike_timer == 20) {
            lily_pad_angular_velocity += (current_crocodile.direction == 1) ? 3.5f : -3.5f; 
            trigger_screen_shake(14);
            spawn_water_ripple(160, 142);
            spawn_water_splashes(160, 142, 14);
            play_hit_sound();
        }

        if (current_crocodile.strike_timer <= 0) {
            current_crocodile.behavior_state = 3;
            current_crocodile.velocity_x = -current_crocodile.velocity_x;
        }
    } else if (current_crocodile.behavior_state == 3) {
        current_crocodile.position_x += current_crocodile.velocity_x;
        if (current_crocodile.position_x < -40 || current_crocodile.position_x > 360) {
            current_crocodile.behavior_state = 0;
        }
    }

    if (lives == 0) stop_buzz_sound();
}

/* --- WORLD RENDERING --- */
void draw_lotus(int center_x, int center_y) {
    temporary_vertex_x[0] = center_x;     temporary_vertex_y[0] = center_y - 16; 
    temporary_vertex_x[1] = center_x + 5;  temporary_vertex_y[1] = center_y - 2;      
    temporary_vertex_x[2] = center_x - 5;  temporary_vertex_y[2] = center_y - 2;      
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 3, 215);

    temporary_vertex_x[0] = center_x - 7;  temporary_vertex_y[0] = center_y - 13; 
    temporary_vertex_x[1] = center_x + 5;  temporary_vertex_y[1] = center_y - 2;      
    temporary_vertex_x[2] = center_x - 5;  temporary_vertex_y[2] = center_y - 2;      
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 3, 216);

    temporary_vertex_x[0] = center_x + 7;  temporary_vertex_y[0] = center_y - 13; 
    temporary_vertex_x[1] = center_x + 5;  temporary_vertex_y[1] = center_y - 2;      
    temporary_vertex_x[2] = center_x - 5;  temporary_vertex_y[2] = center_y - 2;      
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 3, 217);

    temporary_vertex_x[0] = center_x - 13; temporary_vertex_y[0] = center_y - 8; 
    temporary_vertex_x[1] = center_x + 5;  temporary_vertex_y[1] = center_y;
    temporary_vertex_x[2] = center_x + 4;  temporary_vertex_y[2] = center_y - 4;
    temporary_vertex_x[3] = center_x - 10; temporary_vertex_y[3] = center_y - 2;
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 4, 215);

    temporary_vertex_x[0] = center_x + 13; temporary_vertex_y[0] = center_y - 8; 
    temporary_vertex_x[1] = center_x + 10; temporary_vertex_y[1] = center_y - 2;
    temporary_vertex_x[2] = center_x - 5;  temporary_vertex_y[2] = center_y;
    temporary_vertex_x[3] = center_x - 4;  temporary_vertex_y[3] = center_y - 4;
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 4, 216);

    temporary_vertex_x[0] = center_x;     temporary_vertex_y[0] = center_y - 10; 
    temporary_vertex_x[1] = center_x + 5;  temporary_vertex_y[1] = center_y;      
    temporary_vertex_x[2] = center_x - 5;  temporary_vertex_y[2] = center_y;      
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 3, 217);
}

void draw_lily_pad(int center_x, int center_y, int *pad_edge_x, int *pad_edge_y, unsigned char *slice_colors, float tilt_factor_y, int thickness) {
    int slice_index, i;
    for (slice_index = 0; slice_index < 8; slice_index++) {
        int next_slice_index = (slice_index + 1) % 8;
        int slice_center_x = center_x;
        int slice_center_y = center_y;

        int edge_a_x = center_x + pad_edge_x[slice_index];
        int edge_a_y = center_y + (int)((edge_a_x - center_x) * tilt_factor_y) + pad_edge_y[slice_index];

        int edge_b_x = center_x + pad_edge_x[next_slice_index];
        int edge_b_y = center_y + (int)((edge_b_x - center_x) * tilt_factor_y) + pad_edge_y[next_slice_index];

        if (slice_index == 3) {
            int notch_x = slice_center_x + (edge_a_x - slice_center_x) * 65 / 100;
            int notch_y = slice_center_y + (edge_a_y - slice_center_y) * 65 / 100;
            
            temporary_vertex_x[0] = slice_center_x; temporary_vertex_y[0] = slice_center_y;
            temporary_vertex_x[1] = notch_x; temporary_vertex_y[1] = notch_y;
            temporary_vertex_x[2] = edge_b_x;     temporary_vertex_y[2] = edge_b_y;
            draw_polygon(temporary_vertex_x, temporary_vertex_y, 3, slice_colors[slice_index]);
            continue;
        }

        temporary_vertex_x[0] = slice_center_x; temporary_vertex_y[0] = slice_center_y;
        temporary_vertex_x[1] = edge_a_x;        temporary_vertex_y[1] = edge_a_y;
        temporary_vertex_x[2] = edge_b_x;        temporary_vertex_y[2] = edge_b_y;
        draw_polygon(temporary_vertex_x, temporary_vertex_y, 3, slice_colors[slice_index]);
    }

    for (i = 0; i < 8; i++) {
        if (i == 3) continue;

        int next = (i + 1) % 8;
        int edge_a_x = center_x + pad_edge_x[i];
        int edge_a_y = center_y + (int)((edge_a_x - center_x) * tilt_factor_y) + pad_edge_y[i];
        int edge_b_x = center_x + pad_edge_x[next];
        int edge_b_y = center_y + (int)((edge_b_x - center_x) * tilt_factor_y) + pad_edge_y[next];

        temporary_vertex_x[0] = edge_a_x;    temporary_vertex_x[1] = edge_b_x; 
        temporary_vertex_x[2] = edge_b_x;    temporary_vertex_x[3] = edge_a_x;
        temporary_vertex_y[0] = edge_a_y;    temporary_vertex_y[1] = edge_b_y; 
        temporary_vertex_y[2] = edge_b_y - thickness; temporary_vertex_y[3] = edge_a_y - thickness; 
        draw_polygon(temporary_vertex_x, temporary_vertex_y, 4, 223);
    }
}

void draw_small_lily_pad(int center_x, int center_y) {
    int small_pad_edge_x[8] = {  0,   12,   16,   12,    0,  -12,  -16,  -12 };
    int small_pad_edge_y[8] = { -4,   -3,    0,    3,    4,    3,    0,   -3 };
    unsigned char mini_slice_colors[8] = { 220, 221, 222, 221, 220, 221, 222, 221 };

    draw_lily_pad(center_x, center_y, small_pad_edge_x, small_pad_edge_y, mini_slice_colors, 0.0f, 2);
    draw_lotus(center_x, center_y - 2);

    temporary_vertex_x[0] = center_x - 12; temporary_vertex_y[0] = center_y + 4;
    temporary_vertex_x[1] = center_x + 12; temporary_vertex_y[1] = center_y + 4;
    temporary_vertex_x[2] = center_x + 12; temporary_vertex_y[2] = center_y + 8;
    temporary_vertex_x[3] = center_x - 12; temporary_vertex_y[3] = center_y + 8;
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 4, 241);
}

void draw_log(int log_screen_x, int log_screen_y) {
    int dx[6], dy[6], ex[6], ey[6];
    int comp = 45, i;

    dx[0] = log_screen_x;     dy[0] = log_screen_y - 12;
    dx[1] = log_screen_x - 6; dy[1] = log_screen_y - 6;
    dx[2] = log_screen_x - 6; dy[2] = log_screen_y + 2;
    dx[3] = log_screen_x;     dy[3] = log_screen_y + 8;
    dx[4] = log_screen_x + 8; dy[4] = log_screen_y + 2;
    dx[5] = log_screen_x + 8; dy[5] = log_screen_y - 6;

    for (i = 0; i < 6; i++) {
        ex[i] = dx[i] - comp;
        ey[i] = dy[i];
    }
    
    draw_polygon(ex, ey, 6, 238); 
    
    temporary_vertex_x[0] = ex[0]; temporary_vertex_x[1] = dx[0]; temporary_vertex_x[2] = dx[1]; temporary_vertex_x[3] = ex[1];
    temporary_vertex_y[0] = ey[0]; temporary_vertex_y[1] = dy[0]; temporary_vertex_y[2] = dy[1]; temporary_vertex_y[3] = ey[1];
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 4, 236); 

    temporary_vertex_x[0] = ex[1]; temporary_vertex_x[1] = dx[1]; temporary_vertex_x[2] = dx[2]; temporary_vertex_x[3] = ex[2];
    temporary_vertex_y[0] = ey[1]; temporary_vertex_y[1] = dy[1]; temporary_vertex_y[2] = dy[2]; temporary_vertex_y[3] = ey[2];
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 4, 237); 

    temporary_vertex_x[0] = ex[2]; temporary_vertex_x[1] = dx[2]; temporary_vertex_x[2] = dx[3]; temporary_vertex_x[3] = ex[3];
    temporary_vertex_y[0] = ey[2]; temporary_vertex_y[1] = dy[2]; temporary_vertex_y[2] = dy[3]; temporary_vertex_y[3] = ey[3];
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 4, 238); 

    draw_polygon(dx, dy, 6, 235);
}

void draw_frog(int frog_screen_x, int frog_screen_y, float scale_x, float scale_y, int direction, float leg_flex, unsigned char top_color, unsigned char side_color, unsigned char shadow_color, unsigned char throat_color) {
    #define VX(val) (frog_screen_x + (int)((val) * scale_x * direction))
    #define VY(val) (frog_screen_y + (int)((val) * scale_y))

    temporary_vertex_x[0] = VX(-34); temporary_vertex_y[0] = VY(-4);
    temporary_vertex_x[1] = VX(5);    temporary_vertex_y[1] = VY(-10);
    temporary_vertex_x[2] = VX(-15); temporary_vertex_y[2] = VY(6);
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 3, shadow_color); 

    temporary_vertex_x[0] = VX(11); temporary_vertex_y[0] = VY(0);
    temporary_vertex_x[1] = VX(18); temporary_vertex_y[1] = VY(-3);
    temporary_vertex_x[2] = VX(30); temporary_vertex_y[2] = VY(7);
    temporary_vertex_x[3] = VX(30); temporary_vertex_y[3] = VY(12);
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 4, side_color); 

    temporary_vertex_x[0] = VX(11); temporary_vertex_y[0] = VY(6);
    temporary_vertex_x[1] = VX(11); temporary_vertex_y[1] = VY(0);
    temporary_vertex_x[2] = VX(30); temporary_vertex_y[2] = VY(12);
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 3, shadow_color); 

    temporary_vertex_x[0] = VX(5);  temporary_vertex_y[0] = VY(-10);
    temporary_vertex_x[1] = VX(30); temporary_vertex_y[1] = VY(-14);
    temporary_vertex_x[2] = VX(15); temporary_vertex_y[2] = VY(0);
    temporary_vertex_x[3] = VX(-15);temporary_vertex_y[3] = VY(6);
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 4, throat_color); 

    temporary_vertex_x[0] = VX(25); temporary_vertex_y[0] = VY(5);
    temporary_vertex_x[1] = VX(25); temporary_vertex_y[1] = VY(10);
    temporary_vertex_x[2] = VX(30); temporary_vertex_y[2] = VY(12);
    temporary_vertex_x[3] = VX(40); temporary_vertex_y[3] = VY(5);
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 4, top_color); 

    temporary_vertex_x[0] = VX(5);  temporary_vertex_y[0] = VY(-10);
    temporary_vertex_x[1] = VX(-34);temporary_vertex_y[1] = VY(-4);
    temporary_vertex_x[2] = VX(-24);temporary_vertex_y[2] = VY(-20);
    temporary_vertex_x[3] = VX(0);  temporary_vertex_y[3] = VY(-28);
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 4, side_color); 

    /* First eye */
    temporary_vertex_x[0] = VX(17.5); temporary_vertex_y[0] = VY(-37.0);
    temporary_vertex_x[1] = VX(22.5); temporary_vertex_y[1] = VY(-35.5);
    temporary_vertex_x[2] = VX(24.5); temporary_vertex_y[2] = VY(-30.0);
    temporary_vertex_x[3] = VX(22.5); temporary_vertex_y[3] = VY(-24.5);
    temporary_vertex_x[4] = VX(17.5); temporary_vertex_y[4] = VY(-23.0);
    temporary_vertex_x[5] = VX(12.5); temporary_vertex_y[5] = VY(-24.5);
    temporary_vertex_x[6] = VX(10.5); temporary_vertex_y[6] = VY(-30.0);
    temporary_vertex_x[7] = VX(12.5); temporary_vertex_y[7] = VY(-35.5);
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 8, 0); 

    temporary_vertex_x[0] = VX(19.0); temporary_vertex_y[0] = VY(-35.0);
    temporary_vertex_x[1] = VX(22.5); temporary_vertex_y[1] = VY(-34.0);
    temporary_vertex_x[2] = VX(24.0); temporary_vertex_y[2] = VY(-30.0);
    temporary_vertex_x[3] = VX(22.5); temporary_vertex_y[3] = VY(-26.0);
    temporary_vertex_x[4] = VX(19.0); temporary_vertex_y[4] = VY(-25.0);
    temporary_vertex_x[5] = VX(15.5); temporary_vertex_y[5] = VY(-26.0);
    temporary_vertex_x[6] = VX(14.0); temporary_vertex_y[6] = VY(-30.0);
    temporary_vertex_x[7] = VX(15.5); temporary_vertex_y[7] = VY(-34.0);
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 8, 1); 

    temporary_vertex_x[0] = VX(19.5); temporary_vertex_y[0] = VY(-32.5);
    temporary_vertex_x[1] = VX(21.0); temporary_vertex_y[1] = VY(-32.0);
    temporary_vertex_x[2] = VX(21.5); temporary_vertex_y[2] = VY(-30.0);
    temporary_vertex_x[3] = VX(21.0); temporary_vertex_y[3] = VY(-28.0);
    temporary_vertex_x[4] = VX(19.5); temporary_vertex_y[4] = VY(-27.5);
    temporary_vertex_x[5] = VX(18.0); temporary_vertex_y[5] = VY(-28.0);
    temporary_vertex_x[6] = VX(17.5); temporary_vertex_y[6] = VY(-30.0);
    temporary_vertex_x[7] = VX(18.0); temporary_vertex_y[7] = VY(-32.0);
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 8, 0);

    temporary_vertex_x[0] = VX(5);  temporary_vertex_y[0] = VY(-10);
    temporary_vertex_x[1] = VX(30); temporary_vertex_y[1] = VY(-14);
    temporary_vertex_x[2] = VX(15); temporary_vertex_y[2] = VY(-30);
    temporary_vertex_x[3] = VX(0);  temporary_vertex_y[3] = VY(-28);
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 4, side_color); 

    temporary_vertex_x[0] = VX(5);  temporary_vertex_y[0] = VY(-10);
    temporary_vertex_x[1] = VX(30); temporary_vertex_y[1] = VY(-14);
    temporary_vertex_x[2] = VX(25); temporary_vertex_y[2] = VY(-20);
    temporary_vertex_x[3] = VX(17); temporary_vertex_y[3] = VY(-18);
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 4, top_color); 

    /* Second eye */
    temporary_vertex_x[0] = VX(4.5);  temporary_vertex_y[0] = VY(-37.0);
    temporary_vertex_x[1] = VX(9.5);  temporary_vertex_y[1] = VY(-35.5);
    temporary_vertex_x[2] = VX(11.5); temporary_vertex_y[2] = VY(-30.0);
    temporary_vertex_x[3] = VX(9.5);  temporary_vertex_y[3] = VY(-24.5);
    temporary_vertex_x[4] = VX(4.5);  temporary_vertex_y[4] = VY(-23.0);
    temporary_vertex_x[5] = VX(-0.5); temporary_vertex_y[5] = VY(-24.5);
    temporary_vertex_x[6] = VX(-2.5); temporary_vertex_y[6] = VY(-30.0);
    temporary_vertex_x[7] = VX(-0.5); temporary_vertex_y[7] = VY(-35.5);
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 8, 0);

    temporary_vertex_x[0] = VX(6.0);  temporary_vertex_y[0] = VY(-35.0);
    temporary_vertex_x[1] = VX(9.5);  temporary_vertex_y[1] = VY(-34.0);
    temporary_vertex_x[2] = VX(11.0); temporary_vertex_y[2] = VY(-30.0);
    temporary_vertex_x[3] = VX(9.5);  temporary_vertex_y[3] = VY(-26.0);
    temporary_vertex_x[4] = VX(6.0);  temporary_vertex_y[4] = VY(-25.0);
    temporary_vertex_x[5] = VX(2.5);  temporary_vertex_y[5] = VY(-26.0);
    temporary_vertex_x[6] = VX(1.0);  temporary_vertex_y[6] = VY(-30.0);
    temporary_vertex_x[7] = VX(2.5);  temporary_vertex_y[7] = VY(-34.0);
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 8, 1); 

    temporary_vertex_x[0] = VX(6.5);  temporary_vertex_y[0] = VY(-32.5);
    temporary_vertex_x[1] = VX(8.0);  temporary_vertex_y[1] = VY(-32.0);
    temporary_vertex_x[2] = VX(8.5);  temporary_vertex_y[2] = VY(-30.0);
    temporary_vertex_x[3] = VX(8.0);  temporary_vertex_y[3] = VY(-28.0);
    temporary_vertex_x[4] = VX(6.5);  temporary_vertex_y[4] = VY(-27.5);
    temporary_vertex_x[5] = VX(5.0);  temporary_vertex_y[5] = VY(-28.0);
    temporary_vertex_x[6] = VX(4.5);  temporary_vertex_y[6] = VY(-30.0);
    temporary_vertex_x[7] = VX(5.0);  temporary_vertex_y[7] = VY(-32.0);
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 8, 0);

    /* Front legs */
    temporary_vertex_x[0] = VX(17 - 20);                     temporary_vertex_y[0] = VY(6 - 14);
    temporary_vertex_x[1] = VX(25 - 20);                     temporary_vertex_y[1] = VY(8 - 14);
    temporary_vertex_x[2] = VX(16 - 20 - (int)(leg_flex * 3.0f));           temporary_vertex_y[2] = VY(22 - 14 - (int)(leg_flex * 4.0f));
    temporary_vertex_x[3] = VX(10 - 20 - (int)(leg_flex * 4.0f));           temporary_vertex_y[3] = VY(28 - 14 - (int)(leg_flex * 5.0f));
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 4, shadow_color); 

    temporary_vertex_x[0] = VX(25 - 20);                     temporary_vertex_y[0] = VY(8 - 14);
    temporary_vertex_x[1] = VX(16 - 20 - (int)(leg_flex * 3.0f));           temporary_vertex_y[1] = VY(22 - 14 - (int)(leg_flex * 4.0f));
    temporary_vertex_x[2] = VX(23 - 20 - (int)(leg_flex * 2.0f));           temporary_vertex_y[2] = VY(19 - 14 - (int)(leg_flex * 3.0f));
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 3, throat_color); 

    temporary_vertex_x[0] = VX(16 - 20 - (int)(leg_flex * 3.0f));           temporary_vertex_y[0] = VY(22 - 14 - (int)(leg_flex * 4.0f));
    temporary_vertex_x[1] = VX(23 - 20 - (int)(leg_flex * 2.0f));           temporary_vertex_y[1] = VY(19 - 14 - (int)(leg_flex * 3.0f));
    temporary_vertex_x[2] = VX(35 - 20);                     temporary_vertex_y[2] = VY(29 - 14);
    temporary_vertex_x[3] = VX(35 - 20);                     temporary_vertex_y[3] = VY(34 - 14);
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 4, shadow_color); 

    temporary_vertex_x[0] = VX(10 - 20 - (int)(leg_flex * 4.0f));           temporary_vertex_y[0] = VY(28 - 14 - (int)(leg_flex * 5.0f));
    temporary_vertex_x[1] = VX(16 - 20 - (int)(leg_flex * 3.0f));           temporary_vertex_y[1] = VY(22 - 14 - (int)(leg_flex * 4.0f));
    temporary_vertex_x[2] = VX(35 - 20);                     temporary_vertex_y[2] = VY(34 - 14);
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 3, throat_color); 

    temporary_vertex_x[0] = VX(35 - 20);                     temporary_vertex_y[0] = VY(29 - 14);
    temporary_vertex_x[1] = VX(35 - 20);                     temporary_vertex_y[1] = VY(34 - 14);
    temporary_vertex_x[2] = VX(40 - 20);                     temporary_vertex_y[2] = VY(36 - 14);
    temporary_vertex_x[3] = VX(50 - 20);                     temporary_vertex_y[3] = VY(29 - 14);
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 4, side_color);

    /* Rear leg */
    temporary_vertex_x[0] = VX(-20);                         temporary_vertex_y[0] = VY(0);
    temporary_vertex_x[1] = VX(-25);                         temporary_vertex_y[1] = VY(-5);
    temporary_vertex_x[2] = VX(-45 + (int)(leg_flex * 8.0f));               temporary_vertex_y[2] = VY(-17 - (int)(leg_flex * 5.0f));
    temporary_vertex_x[3] = VX(-50 + (int)(leg_flex * 6.0f));               temporary_vertex_y[3] = VY(5 - (int)(leg_flex * 4.0f));
    temporary_vertex_x[4] = VX(-40 + (int)(leg_flex * 5.0f));               temporary_vertex_y[4] = VY(-10 - (int)(leg_flex * 4.0f));
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 5, throat_color); 

    temporary_vertex_x[0] = VX(-20);                         temporary_vertex_y[0] = VY(0);
    temporary_vertex_x[1] = VX(-40 + (int)(leg_flex * 5.0f));               temporary_vertex_y[1] = VY(0 - (int)(leg_flex * 3.0f));
    temporary_vertex_x[2] = VX(-45 + (int)(leg_flex * 7.0f));               temporary_vertex_y[2] = VY(5 - (int)(leg_flex * 4.0f));
    temporary_vertex_x[3] = VX(-50 + (int)(leg_flex * 6.0f));               temporary_vertex_y[3] = VY(5 - (int)(leg_flex * 4.0f));
    temporary_vertex_x[4] = VX(-40 + (int)(leg_flex * 5.0f));               temporary_vertex_y[4] = VY(-10 - (int)(leg_flex * 4.0f));
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 5, side_color); 

    temporary_vertex_x[0] = VX(-45 + (int)(leg_flex * 7.0f));               temporary_vertex_y[0] = VY(5 - (int)(leg_flex * 4.0f));
    temporary_vertex_x[1] = VX(-50 + (int)(leg_flex * 6.0f));               temporary_vertex_y[1] = VY(5 - (int)(leg_flex * 4.0f));
    temporary_vertex_x[2] = VX(-57 + (int)(leg_flex * 9.0f));               temporary_vertex_y[2] = VY(14 - (int)(leg_flex * 6.0f));
    temporary_vertex_x[3] = VX(-45 + (int)(leg_flex * 7.0f));               temporary_vertex_y[3] = VY(18 - (int)(leg_flex * 6.0f));
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 4, shadow_color); 
    
    #undef VX
    #undef VY
}

void draw_background() {
    int layout_y, i;

    for (layout_y = 0; layout_y < LAYOUT_HEIGHT; layout_y++) {
        unsigned char sky_color;
        if (layout_y < 30)       sky_color = 240;
        else if (layout_y < 50)  sky_color = 241;
        else if (layout_y < 60)  sky_color = 242;
        else if (layout_y < 70)  sky_color = 243;
        else if (layout_y < 75)  sky_color = 239;
        else if (layout_y < 110) sky_color = 244;
        else if (layout_y < 130) sky_color = 243;
        else               sky_color = 242;

        fill_layout_rectangle(0, layout_y, LAYOUT_WIDTH, layout_y + 1, sky_color);
    }

    ScreenLine background_lines[] = {
        {91, 107, 156, 105, 241}, {136, 124, 211, 118, 241}, {239, 97, 256, 97, 241},
        {231, 100, 260, 99, 241}, {14, 90, 51, 89, 241}, {18, 174, 84, 172, 241},
        {219, 164, 289, 154, 241}, {203, 170, 246, 165, 241}, {52, 147, 80, 147, 241},
        {296, 76, 259, 75, 241}, {138, 79, 176, 79, 241}
    };
    int background_line_count = sizeof(background_lines) / sizeof(ScreenLine);
    for (i = 0; i < background_line_count; i++) {
        draw_line(background_lines[i].x0, background_lines[i].y0, background_lines[i].x1, background_lines[i].y1, background_lines[i].color);
    }

    int star_positions_x[15] = { 25, 60, 95, 130, 165, 200, 235, 270, 305, 45, 115, 185, 255, 290, 80 };
    int star_positions_y[15] = { 10, 25, 15, 35,  8,   20,  30,  12,  22,  50, 45,  55,  62,  40,  68 };
    
    for (i = 0; i < 15; i++) {
        int star_x = star_positions_x[i];
        int star_y = star_positions_y[i];
        if (star_y >= 0 && star_y <= 70 && star_x >= 0 && star_x < LAYOUT_WIDTH) {
            put_layout_pixel(star_x, star_y, 1);
            if (i % 3 == 0) {
                put_layout_pixel(star_x + 1, star_y, 240);
                put_layout_pixel(star_x - 1, star_y, 240);
            }
        }
    }

    int moon_center_x = 275, moon_center_y = 28;
    int moon_vertex_x[12] = { 0,  12,  20,  24,  20,  12,  0, -12, -20, -24, -20, -12 };
    int moon_vertex_y[12] = {-24, -20, -12,   0,  12,  20, 24,  20,  12,   0, -12, -20 };
    
    for (i = 0; i < 12; i++) {
        int next_vertex_index = (i + 1) % 12;
        temporary_vertex_x[0] = moon_center_x;                         temporary_vertex_y[0] = moon_center_y;
        temporary_vertex_x[1] = moon_center_x + moon_vertex_x[i];             temporary_vertex_y[1] = moon_center_y + moon_vertex_y[i];
        temporary_vertex_x[2] = moon_center_x + moon_vertex_x[next_vertex_index];   temporary_vertex_y[2] = moon_center_y + moon_vertex_y[next_vertex_index];
        unsigned char face_color = (i < 4) ? 131 : (i < 6) ? 132 : 133;
        draw_polygon(temporary_vertex_x, temporary_vertex_y, 3, face_color);
    }

    RenderShape background_plants[] = {
        {4, {9, 5, 12, 11}, {98, 88, 88, 98}, 204},
        {3, {5, 11, 10}, {86, 78, 88}, 205},
        {5, {15, 15, 10, 17, 17}, {97, 77, 61, 77, 98}, 206},
        {7, {17, 18, 9, 8, 11, 19, 19}, {96, 76, 61, 48, 61, 76, 97}, 207},
        {4, {10, 8, 7, 13}, {56, 48, 39, 56}, 200},
        {4, {6, 6, 2, 6}, {54, 40, 53, 60}, 201},
        {5, {21, 23, 31, 29, 28}, {96, 80, 71, 82, 96}, 223},
        {5, {30, 33, 40, 35, 33}, {94, 69, 45, 69, 94}, 205},
        {3, {33, 34, 37}, {93, 69, 92}, 230},
        {5, {39, 44, 41, 47, 43}, {94, 78, 62, 78, 94}, 246},
        {4, {40, 46, 46, 39}, {71, 71, 56, 60}, 203},
        {3, {39, 36, 42}, {58, 72, 71}, 200},
        {3, {0, 6, 0}, {176, 199, 198}, 206},
        {3, {-1, -1, 6}, {175, 163, 198}, 205},
        {3, {-1, 5, 6}, {166, 157, 198}, 204},
        {3, {5, 14, 6}, {180, 199, 199}, 206},
        {3, {5, 13, 13}, {180, 183, 198}, 205},
        {3, {5, 13, 13}, {180, 159, 182}, 231},
        {4, {11, 23, 20, 12}, {182, 181, 199, 198}, 222},
        {3, {13, 19, 21}, {181, 164, 180}, 230},
        {4, {22, 31, 28, 20}, {182, 190, 199, 199}, 232},
        {3, {23, 33, 31}, {182, 176, 188}, 230},
        {3, {310, 292, 297}, {198, 185, 199}, 206},
        {3, {291, 318, 309}, {185, 199, 198}, 205},
        {4, {319, 303, 289, 319}, {198, 190, 171, 190}, 223},
        {3, {288, 319, 319}, {170, 180, 188}, 204},
        {3, {301, 300, 319}, {173, 165, 179}, 223},
        {3, {300, 318, 319}, {165, 168, 176}, 207},
        {4, {6, 4, 10, 10}, {98, 106, 106, 97}, 241},
        {6, {14, 12, 5, 10, 15, 17}, {96, 111, 121, 122, 112, 97}, 241},
        {4, {21, 22, 28, 29}, {96, 109, 107, 95}, 241},
        {6, {32, 31, 29, 35, 43, 42}, {94, 107, 126, 105, 106, 92}, 241},
        {4, {99, 99, 111, 108}, {89, 83, 82, 90}, 235},
        {4, {99, 101, 111, 109}, {89, 94, 94, 88}, 236},
        {4, {111, 115, 111, 108}, {82, 87, 93, 88}, 237},
        {4, {99, 101, 111, 109}, {94, 88, 97, 91}, 241}
    };
    int background_plant_count = sizeof(background_plants) / sizeof(RenderShape);
    for (i = 0; i < background_plant_count; i++) {
        draw_polygon(background_plants[i].vertex_x, background_plants[i].vertex_y, background_plants[i].vertex_count, background_plants[i].color);
    }

    draw_small_lily_pad(55, 145);
}

/* --- CROCODILE SPRITE --- */
void draw_crocodile_sprite(float x, float y, int state, int direction, int strike_timer) {
    int center_x = (int)x;
    int center_y = (int)y;
    
    int offset_x = 0;
    if (state == 2) {
        int strike_offset = (20 - abs(20 - strike_timer));
        offset_x = strike_offset * direction;
    }

    int jx = center_x + offset_x;
    int jy = center_y;

    /* Source sprite pivot: X = 129, Y = 72. */
    #define JX(vx_orig) (jx + ((vx_orig) - 129) * (-direction))
    #define JY(vy_orig) (jy + ((vy_orig) - 72))

    // Polygon 1 (palette color 204)
    temporary_vertex_x[0] = JX(137); temporary_vertex_y[0] = JY(64);
    temporary_vertex_x[1] = JX(140); temporary_vertex_y[1] = JY(56);
    temporary_vertex_x[2] = JX(146); temporary_vertex_y[2] = JY(55);
    temporary_vertex_x[3] = JX(151); temporary_vertex_y[3] = JY(63);
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 4, 204);

    // Polygon 2 (palette color 207)
    temporary_vertex_x[0] = JX(151); temporary_vertex_y[0] = JY(62);
    temporary_vertex_x[1] = JX(136); temporary_vertex_y[1] = JY(63);
    temporary_vertex_x[2] = JX(113); temporary_vertex_y[2] = JY(68);
    temporary_vertex_x[3] = JX(119); temporary_vertex_y[3] = JY(74);
    temporary_vertex_x[4] = JX(156); temporary_vertex_y[4] = JY(71);
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 5, 207);

    // Polygon 3 (palette color 204)
    temporary_vertex_x[0] = JX(156); temporary_vertex_y[0] = JY(70);
    temporary_vertex_x[1] = JX(152); temporary_vertex_y[1] = JY(62);
    temporary_vertex_x[2] = JX(143); temporary_vertex_y[2] = JY(62);
    temporary_vertex_x[3] = JX(141); temporary_vertex_y[3] = JY(71);
    temporary_vertex_x[4] = JX(118); temporary_vertex_y[4] = JY(74);
    temporary_vertex_x[5] = JX(112); temporary_vertex_y[5] = JY(68);
    temporary_vertex_x[6] = JX(106); temporary_vertex_y[6] = JY(70);
    temporary_vertex_x[7] = JX(110); temporary_vertex_y[7] = JY(82);
    temporary_vertex_x[8] = JX(111); temporary_vertex_y[8] = JY(89);
    temporary_vertex_x[9] = JX(158); temporary_vertex_y[9] = JY(84);
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 10, 204);

    // Polygon 4 (palette color 1)
    temporary_vertex_x[0] = JX(145); temporary_vertex_y[0] = JY(63);
    temporary_vertex_x[1] = JX(146); temporary_vertex_y[1] = JY(70);
    temporary_vertex_x[2] = JX(150); temporary_vertex_y[2] = JY(69);
    temporary_vertex_x[3] = JX(151); temporary_vertex_y[3] = JY(63);
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 4, 1);

    // Polygon 5 (palette color 2)
    temporary_vertex_x[0] = JX(146); temporary_vertex_y[0] = JY(62);
    temporary_vertex_x[1] = JX(147); temporary_vertex_y[1] = JY(65);
    temporary_vertex_x[2] = JX(150); temporary_vertex_y[2] = JY(62);
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 3, 2);

    // Polygon 6 (palette color 206)
    temporary_vertex_x[0] = JX(106); temporary_vertex_y[0] = JY(69);
    temporary_vertex_x[1] = JX(101); temporary_vertex_y[1] = JY(73);
    temporary_vertex_x[2] = JX(100); temporary_vertex_y[2] = JY(80);
    temporary_vertex_x[3] = JX(110); temporary_vertex_y[3] = JY(88);
    temporary_vertex_x[4] = JX(110); temporary_vertex_y[4] = JY(80);
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 5, 206);

    // Polygon 7 (palette color 245)
    temporary_vertex_x[0] = JX(111); temporary_vertex_y[0] = JY(80);
    temporary_vertex_x[1] = JX(156); temporary_vertex_y[1] = JY(75);
    temporary_vertex_x[2] = JX(156); temporary_vertex_y[2] = JY(83);
    draw_polygon(temporary_vertex_x, temporary_vertex_y, 3, 245);

    #undef JX
    #undef JY
}

void draw_game_scene() {
    int i;
    
    draw_background();
    draw_small_lily_pad(250, 100);
    draw_small_lily_pad(270, 120);

    float tilt_factor_y = lily_pad_tilt * 0.06f;
    int center_x = 160, center_y = 142;
    
    int ripple_left_x = center_x - 95, ripple_right_x = center_x + 95;
    int ripple_y = center_y + (int)(lily_pad_angular_velocity * 3.0f) + 5; 
    draw_line(ripple_left_x, ripple_y + 12, ripple_right_x, ripple_y + 12, 244);
    draw_line(ripple_left_x + 10, ripple_y + 14, ripple_right_x - 10, ripple_y + 14, 244);

    int pad_edge_x[8] = {  0,   65,   90,   65,    0,  -65,  -90,  -65 };
    int pad_edge_y[8] = { -22, -20,    0,   20,   22,   20,    0,  -20 }; 
    unsigned char slice_colors[8] = { 220, 221, 222, 221, 220, 221, 222, 221 };
    
    draw_lily_pad(center_x, center_y, pad_edge_x, pad_edge_y, slice_colors, tilt_factor_y, 6);

    int frog_screen_x = (int)frog_position_x + 10; 
    int frog_screen_y = (int)frog_position_y + (int)((frog_position_x - 160) * tilt_factor_y * 0.5f) - 4;
    
    unsigned char top_color = (selected_frog_color == 0) ? 230 : 225;
    unsigned char side_color = (selected_frog_color == 0) ? 231 : 226;
    unsigned char shadow_color = (selected_frog_color == 0) ? 232 : 227;
    unsigned char throat_color = (selected_frog_color == 0) ? 233 : 228;

    float jump_flex = is_frog_grounded ? 0.0f : 1.0f;
    float frog_scale_x = 0.90f;
    float frog_scale_y = 0.90f;

    if (!is_frog_grounded) {
        /* The airborne silhouette is taller and narrower. */
        frog_scale_x = 0.84f;
        frog_scale_y = 0.98f;
    } else if (frog_landing_timer > 0) {
        /* Landing squash fades across five frames. */
        float impact_amount = (float)frog_landing_timer / 5.0f;
        frog_scale_x = 0.90f + 0.10f * impact_amount;
        frog_scale_y = 0.90f - 0.14f * impact_amount;
    }

    draw_frog(frog_screen_x, frog_screen_y, frog_scale_x, frog_scale_y, frog_facing_direction, jump_flex, top_color, side_color, shadow_color, throat_color);
    
    /* Stun indicator. */
    if (frog_stun_timer > 0) {
        float ang = (float)frog_stun_timer * 0.35f;
        
        int star_cx = frog_screen_x + (int)(cosf(ang) * 14);
        int star_cy = frog_screen_y - 34 + (int)(sinf(ang * 2.0f) * 4);
        for (int dy = -1; dy <= 1; dy++) {
            for (int dx = -1; dx <= 1; dx++) {
                if (abs(dx) + abs(dy) <= 1) {
                    int px = star_cx + dx;
                    int py = star_cy + dy;
                    put_layout_pixel(px, py, 251);
                }
            }
        }
        
        int star2_cx = frog_screen_x + (int)(cosf(ang + 3.14f) * 14);
        int star2_cy = frog_screen_y - 34 + (int)(sinf((ang + 3.14f) * 2.0f) * 4);
        for (int dy = -1; dy <= 1; dy++) {
            for (int dx = -1; dx <= 1; dx++) {
                if (abs(dx) + abs(dy) <= 1) {
                    int px = star2_cx + dx;
                    int py = star2_cy + dy;
                    put_layout_pixel(px, py, 251);
                }
            }
        }
    }

    if (is_tongue_active) {
        for (i = -2; i <= 2; i++) {
            int base_x = frog_screen_x + (int)(14 * 0.90 * frog_facing_direction);
            int base_y = frog_screen_y + (int)(-8 * 0.90);
            draw_line(base_x, base_y + i, tongue_target_x, tongue_target_y + i, 249);
        }
    }

    if (current_log.is_active) {
        draw_log((int)current_log.position_x, (int)current_log.position_y);
    }

    if (current_fly.is_active) {
        int mx = (int)current_fly.position_x, my = (int)current_fly.position_y;
        if (mx > 10 && mx < 310 && my > 5 && my < 190) {
            put_layout_pixel(mx, my, 0);
            put_layout_pixel(mx - 1, my, 0);
            put_layout_pixel(mx + 1, my, 0);
            put_layout_pixel(mx, my - 1, 0);
            put_layout_pixel(mx, my + 1, 0);

            if (((int)(fly_animation_time * 4)) % 2 == 0) {
                draw_line(mx - 1, my - 1, mx - 4, my - 3, 1);
                draw_line(mx - 1, my - 2, mx - 3, my - 4, 1);
                draw_line(mx + 1, my - 1, mx + 4, my - 3, 1);
                draw_line(mx + 1, my - 2, mx + 3, my - 4, 1);
            } else {
                draw_line(mx - 2, my, mx - 5, my - 1, 1);
                draw_line(mx - 2, my - 1, mx - 4, my - 2, 1);
                draw_line(mx + 2, my, mx + 5, my - 1, 1);
                draw_line(mx + 2, my - 1, mx + 4, my - 2, 1);
            }
        }
    }

    if (is_dragonfly_active) {
        int lx = (int)dragonfly_position_x;
        int ly = (int)dragonfly_position_y;
        if (lx > 5 && lx < 315) {
            draw_line(lx - 6, ly, lx + 6, ly, 244);
            if (((int)(dragonfly_animation_time * 6)) % 2 == 0) {
                draw_line(lx - 2, ly - 1, lx - 5, ly - 4, 1);
                draw_line(lx + 2, ly - 1, lx + 5, ly - 4, 1);
                draw_line(lx - 1, ly + 1, lx - 4, ly + 4, 1);
                draw_line(lx + 1, ly + 1, lx + 4, ly + 4, 1);
            } else {
                draw_line(lx - 2, ly, lx - 6, ly - 1, 1);
                draw_line(lx + 2, ly, lx + 6, ly - 1, 1);
                draw_line(lx - 1, ly, lx - 5, ly + 1, 1);
                draw_line(lx + 1, ly, lx + 5, ly + 1, 1);
            }
        }
    }

    update_and_draw_water_ripples();

    /* --- CROCODILE RENDERING --- */
    if (current_crocodile.behavior_state > 0) {
        draw_crocodile_sprite(current_crocodile.position_x, current_crocodile.position_y, current_crocodile.behavior_state, current_crocodile.direction, current_crocodile.strike_timer);
    }

    update_and_draw_water_particles();
    update_and_draw_score_popup();
    draw_tutorial();

    fill_layout_rectangle(0, 188, LAYOUT_WIDTH, LAYOUT_HEIGHT, 0);

    unsigned char ui_color = 252;

    draw_line(10, 191, 10, 196, ui_color);
    draw_line(10, 196, 13, 196, ui_color);
    draw_line(16, 191, 16, 196, ui_color);
    draw_line(19, 191, 19, 196, ui_color);
    draw_line(19, 191, 22, 191, ui_color);
    draw_line(19, 193, 21, 193, ui_color);
    draw_line(25, 191, 25, 196, ui_color);
    draw_line(25, 191, 28, 191, ui_color);
    draw_line(25, 193, 27, 193, ui_color);
    draw_line(25, 196, 28, 196, ui_color);

    for (i = 0; i < MAX_LIVES; i++) {
        int hx = 38 + (i * 10);
        int hy = 191;
        unsigned char heart_color = (i < lives) ? 252 : 2; 

        if (i < lives) {
            put_layout_pixel(hx + 0, hy + 1, heart_color);
            put_layout_pixel(hx + 2, hy + 1, heart_color);
            put_layout_pixel(hx + 0, hy + 2, heart_color);
            put_layout_pixel(hx + 1, hy + 2, heart_color);
            put_layout_pixel(hx + 2, hy + 2, heart_color);
            put_layout_pixel(hx + 1, hy + 3, heart_color);
        } else {
            put_layout_pixel(hx + 1, hy + 2, heart_color);
        }
    }

    int score_label_x = 210;
    draw_glyph(score_label_x, 191, 'S', ui_color);
    draw_glyph(score_label_x + 6, 191, 'C', ui_color);

    char hud_score_text[8];
    sprintf(hud_score_text, "%03d", score);
    draw_text(score_label_x + 16, 191, hud_score_text, ui_color);

    char level_text[16];
    sprintf(level_text, "LV%d", difficulty_level + 1);
    draw_text(150, 191, level_text, ui_color);

    if (slow_motion_timer > 0) {
        if ((slow_motion_timer / 10) % 2 == 0) {
            draw_text_5x7(95, 191, "* SLOW MO *", 244);
        }
    }

    if (tongue_cooldown_timer == 0) {
        draw_line(270, 191, 273, 194, ui_color);
        draw_line(273, 194, 271, 194, ui_color);
        draw_line(271, 194, 274, 197, ui_color);
    }
}

/* --- USER INTERFACE --- */
void draw_beveled_frame(int x1, int y1, int x2, int y2, unsigned char border_color, unsigned char background_color) {
    if (background_color < 255)
        fill_layout_rectangle(x1 + 1, y1 + 1, x2, y2, background_color);

    int bevel_size = 4;
    draw_line(x1 + bevel_size, y1, x2 - bevel_size, y1, border_color); 
    draw_line(x1 + bevel_size, y2, x2 - bevel_size, y2, border_color); 
    draw_line(x1, y1 + bevel_size, x1, y2 - bevel_size, border_color); 
    draw_line(x2, y1 + bevel_size, x2, y2 - bevel_size, border_color); 
    draw_line(x1, y1 + bevel_size, x1 + bevel_size, y1, border_color); 
    draw_line(x2 - bevel_size, y1, x2, y1 + bevel_size, border_color); 
    draw_line(x1, y2 - bevel_size, x1 + bevel_size, y2, border_color); 
    draw_line(x2 - bevel_size, y2, x2, y2 - bevel_size, border_color); 
}

void draw_tutorial() {
    const char *text = NULL;

    if (is_tutorial_active) {
        DWORD elapsed_time = GetTickCount() - tutorial_start_time;
        if (elapsed_time < 1500) text = "GET READY";
        else if (elapsed_time < 3800) text = "LEFT RIGHT JUMP BALANCE";
        else text = "SPACE USE TONGUE";
    } else if (context_hint_text != NULL && GetTickCount() < context_hint_expiration_time) {
        text = context_hint_text;
    }

    if (text != NULL) {
        int width = (int)strlen(text) * 6;
        int x = (LAYOUT_WIDTH - width) / 2;
        draw_beveled_frame(x - 7, 6, x + width + 6, 20, 252, 240);
        draw_text_5x7(x, 10, text, 252);
    }
}

void draw_game_over_screen() {
    int i, x, y;
    draw_background();

    draw_beveled_frame(30, 20, 290, 180, 252, 240);
    
    if (game_state == GAME_STATE_NEW_HIGH_SCORE) {
        int highlight_color = ((GetTickCount() / 180) % 2) ? 245 : 252;
        draw_text_5x7(118, 28, "NEW HIGH SCORE", highlight_color);
        
        char score_message[30];
        sprintf(score_message, "POINTS: %03d", score);
        draw_text_5x7(105, 45, score_message, 245);

        draw_text_5x7(90, 62, "INITIALS:", 252);
        for (i = 0; i < INITIALS_LENGTH; i++) {
            int l_x = 160 + (i * 20);
            int l_y = 62;
            char initials_character[2] = { pending_initials[i], '\0' };

            if (i == initials_cursor_index) {
                draw_beveled_frame(l_x - 3, l_y - 2, l_x + 13, l_y + 12, 252, 243);
                draw_text_5x7(l_x, l_y, initials_character, 252);
            } else {
                draw_text_5x7(l_x, l_y, initials_character, 245);
            }
        }

        for (y = 0; y < HIGH_SCORE_KEYBOARD_ROW_COUNT; y++) {
            for (x = 0; x < HIGH_SCORE_KEYBOARD_COLUMN_COUNT; x++) {
                int k_x = 65 + (x * 28);
                int k_y = 90 + (y * 18);
                char c = high_score_keyboard[y][x];
                if (c == '\0') break;

                char str_c[2] = { c, '\0' };

                if (keyboard_cursor_column == x && keyboard_cursor_row == y) {
                    draw_beveled_frame(k_x - 2, k_y - 2, k_x + 14, k_y + 12, 252, 230);
                    draw_text_5x7(k_x, k_y, str_c, 0);
                } else {
                    draw_text_5x7(k_x, k_y, str_c, 252);
                }
            }
        }

        draw_text(40, 165, "ARROWS TO MOVE | SPACE TO CHOOSE LETTER", 2);
    } else {
        int pulse_y = ((GetTickCount() / 220) % 2) ? 59 : 60;
        draw_text_5x7(120, pulse_y, "YOU'VE FLIPPED!", 252);
        char score_message[30];
        sprintf(score_message, "POINTS: %03d", score);
        draw_text_5x7(130, 90, score_message, 245);

        draw_beveled_frame(70, 125, 250, 155, 252, 245);
        draw_text_5x7(125, 135, "PRESS SPACE", 0);
    }
}

void draw_about_screen() {
    draw_background();
    draw_beveled_frame(24, 18, 296, 180, 252, 240);
    draw_centered_text_5x7(27, "ABOUT & THANKS", 245);

    draw_centered_text_5x7(46, "CREATED BY GABRIEL CHRISTINO", 252);
    draw_centered_text_5x7(58, "AN INDEPENDENT MAKER DRIVEN BY", 252);
    draw_centered_text_5x7(70, "CURIOSITY AND SMALL EXPERIMENTS", 252);
    draw_centered_text_5x7(82, "FROM ARDUINO AND C TO WEB PAGES", 252);
    draw_centered_text_5x7(94, "ALWAYS LEARNING BUILDING AND", 252);
    draw_centered_text_5x7(106, "DISCOVERING SOMETHING NEW", 252);

    draw_centered_text_5x7(124, "SPECIAL THANKS TO MY FAMILY", 245);
    draw_centered_text_5x7(136, "FOR YOUR SUPPORT YOUR IDEAS AND", 245);
    draw_centered_text_5x7(148, "FOR BEING PART OF MY LIFE", 245);

    draw_beveled_frame(70, 157, 250, 172, 252, 243);
    draw_text(121, 162, "PRESS ANY KEY", 252);
}

void draw_menu_ambience(float time_seconds) {
    static const int star_positions_x[6] = { 34, 82, 121, 194, 244, 304 };
    static const int star_positions_y[6] = { 18, 48, 31, 14, 58, 36 };

    /* Independent reflections add motion without distracting from the menu. */
    for (int i = 0; i < 4; i++) {
        int horizontal_offset = (int)(sinf(time_seconds * (1.2f + i * 0.16f) + i) * 8.0f);
        int y = 138 + i * 10;
        draw_line(75 + i * 42 + horizontal_offset, y,
                       96 + i * 42 + horizontal_offset, y, (i % 2) ? 243 : 244);
    }

    for (int i = 0; i < 6; i++) {
        if (((int)(time_seconds * 3.0f + i * 2.0f) % 4) == 0) {
            int x = star_positions_x[i];
            int y = star_positions_y[i];
            put_layout_pixel(x, y, 1);
            put_layout_pixel(x + 1, y, 240);
        }
    }
}

void draw_menu() {
    int i;
    float time_seconds = (float)GetTickCount() * 0.001f;
    int lily_pad_bob_offset = (int)(sinf(time_seconds * 2.0f) * 2.0f);
    unsigned char pulse_color = (((int)(time_seconds * 3.0f) % 2) == 0) ? 252 : 245;

    if (high_score_highlight_timer > 0) high_score_highlight_timer--;
    draw_background();
    draw_menu_ambience(time_seconds);

    draw_text(6, 6, "A ABOUT", pulse_color);

    draw_lotus(160 + (int)(sinf(time_seconds * 1.4f) * 1.0f), 20);

    draw_beveled_frame(60, 18, 260, 38, pulse_color, 243);
    draw_text_5x7(122, 25, "LILLY & FLIP", pulse_color);

    draw_beveled_frame(205, 45, 315, 178, 252, 240);
    draw_text_5x7(242, 52, "TOP 5", pulse_color);

    for (i = 0; i < HIGH_SCORE_COUNT; i++) {
        int y_pos = 68 + (i * 22);
        if (i == latest_high_score_position && high_score_highlight_timer > 0 &&
            ((high_score_highlight_timer / 8) % 2 == 0)) {
            draw_beveled_frame(212, y_pos - 3, 307, y_pos + 10, 245, 243);
        }
        char pos_str[2];
        pos_str[0] = '1' + i;
        pos_str[1] = '\0';
        draw_text_5x7(218, y_pos, pos_str, 252);
        draw_text_5x7(238, y_pos, high_scores[i].initials, 245);

        char score_text[10];
        sprintf(score_text, "%03d", high_scores[i].score);
        draw_text_5x7(275, y_pos, score_text, 245);
    }

    draw_log(250, 180);

    int selector_center_x = 40, selector_center_y = 80;
    draw_line(selector_center_x+10, selector_center_y+8, selector_center_x+15,  selector_center_y+3, pulse_color); 
    draw_line(selector_center_x+15, selector_center_y+3, selector_center_x+20,  selector_center_y+8, pulse_color);
    draw_line(selector_center_x+10, selector_center_y+32, selector_center_x+15, selector_center_y+37, pulse_color); 
    draw_line(selector_center_x+15, selector_center_y+37, selector_center_x+20, selector_center_y+32, pulse_color);

    if (selected_frog_color == 0)
        draw_text_5x7(selector_center_x+6, selector_center_y+16, "FLIP", 230);
    else
        draw_text_5x7(selector_center_x+3, selector_center_y+16, "Lilly", 225);

    int menu_pad_center_x = 130, menu_pad_center_y = 118 + lily_pad_bob_offset;
    int pad_edge_x[8] = {  0,   45,   65,   45,    0,  -45,  -65,  -45 };
    int pad_edge_y[8] = { -16, -14,    0,   14,   16,   14,    0,  -14 };
    unsigned char slice_colors[8] = { 220, 221, 222, 221, 220, 221, 222, 221 };
    
    draw_lily_pad(menu_pad_center_x, menu_pad_center_y, pad_edge_x, pad_edge_y, slice_colors, 0.0f, 5);

    int frog_screen_x = 130;
    int frog_screen_y = 105 + lily_pad_bob_offset;
    unsigned char top_color = (selected_frog_color == 0) ? 230 : 225;
    unsigned char side_color = (selected_frog_color == 0) ? 231 : 226;
    unsigned char shadow_color = (selected_frog_color == 0) ? 232 : 227;
    unsigned char throat_color = (selected_frog_color == 0) ? 233 : 228;

    float breathing_scale_offset = sinf(time_seconds * 3.0f) * 0.012f;
    draw_frog(frog_screen_x, frog_screen_y, 0.75f - breathing_scale_offset, 0.75f + breathing_scale_offset, 1, 0.0f, top_color, side_color, shadow_color, throat_color);

    /* A short, infrequent blink keeps the menu calm. */
    DWORD blink_cycle_time = GetTickCount() % 3800;
    if (blink_cycle_time > 3000 && blink_cycle_time < 3120) {
        draw_line(frog_screen_x + 2, frog_screen_y - 23, frog_screen_x + 20, frog_screen_y - 23, top_color);
        draw_line(frog_screen_x + 2, frog_screen_y - 22, frog_screen_x + 20, frog_screen_y - 22, top_color);
    }

    draw_beveled_frame(45, 153, 175, 178, pulse_color, 245);
    draw_text_5x7(96, 160, "START", 0);
    draw_text(77, 170, "PRESS SPACE", 0);

    if (are_sound_effects_paused) {
        draw_text(48, 182, "PRESS S TO PLAY SOUND", 2);
    } else {
        draw_text(48, 182, "PRESS S TO PAUSE SOUND", pulse_color);
    }

    if (is_music_paused) {
        draw_text(48, 190, "PRESS M TO PLAY MUSIC", 2);
    } else {
        draw_text(48, 190, "PRESS M TO PAUSE MUSIC", pulse_color);
    }
}

/* --- HIGH SCORE FLOW --- */
int find_high_score_position(int new_score) {
    int i;

    /*
     * Find the insertion position only. The table changes after initials are confirmed.
     */
    for (i = 0; i < HIGH_SCORE_COUNT; i++) {
        if (new_score >= high_scores[i].score) {
            pending_high_score = new_score;
            return i;
        }
    }

    return -1;
}

void confirm_new_high_score() {
    int i;

    if (new_high_score_position < 0 || new_high_score_position >= HIGH_SCORE_COUNT)
        return;

    /* Shift entries only after all three initials are confirmed. */
    for (i = HIGH_SCORE_COUNT - 1; i > new_high_score_position; i--) {
        high_scores[i] = high_scores[i - 1];
    }

    high_scores[new_high_score_position].score = pending_high_score;
    strcpy(high_scores[new_high_score_position].initials, pending_initials);
    latest_high_score_position = new_high_score_position;
    high_score_highlight_timer = 150;

    save_high_scores();
}

/* --- ROUND FLOW --- */
void reset_round_state() {
    score = 0;
    lives = MAX_LIVES;
    frog_is_alive = 1;
    difficulty_level = 0;
    frog_stun_timer = 0;
    frog_landing_timer = 0;
    frog_position_x = 160.0f;
    frog_position_y = 127.0f;
    frog_velocity_x = 0.0f;
    frog_velocity_y = 0.0f;
    is_frog_grounded = 1;
    frog_facing_direction = 1;
    lily_pad_tilt = 5.0f;
    lily_pad_angular_velocity = 0.0f;

    next_dragonfly_score = 40;
    is_dragonfly_active = 0;
    dragonfly_position_x = 0.0f;
    dragonfly_position_y = 0.0f;
    dragonfly_velocity_x = 0.0f;
    dragonfly_animation_time = 0.0f;
    slow_motion_timer = 0;
    is_tongue_active = 0;
    tongue_animation_timer = 0;
    tongue_target_x = 0;
    tongue_target_y = 0;
    tongue_cooldown_timer = 0;
    context_hint_text = NULL;
    context_hint_expiration_time = 0;

    score_popup_is_active = 0;
    score_popup_value = 0;
    score_popup_timer = 0;
    screen_shake_remaining_frames = 0;
    memset(water_particles, 0, sizeof(water_particles));
    memset(water_ripples, 0, sizeof(water_ripples));

    current_log.position_x = (float)(80 + (rand() % 160));
    current_log.position_y = -90.0f;
    current_log.speed = 2.8f;
    current_log.is_active = 1;

    current_fly.position_x = (float)(40 + (rand() % 240));
    current_fly.position_y = (float)(30 + (rand() % 30));
    current_fly.speed = 2.0f;
    current_fly.is_active = 1;
    fly_animation_time = 0.0f;

    memset(&current_crocodile, 0, sizeof(current_crocodile));

    if (!has_completed_tutorial) {
        is_tutorial_active = 1;
        tutorial_start_time = GetTickCount();
    } else {
        is_tutorial_active = 0;
    }

    round_start_unlock_time = GetTickCount() + 1500;
    start_buzz_sound();
}

void start_game_over_flow() {
    frog_is_alive = -1;
    game_over_input_unlock_time = GetTickCount() + 3000;
    new_high_score_position = find_high_score_position(score);

    strcpy(pending_initials, "A  ");
    initials_cursor_index = 0;
    keyboard_cursor_column = 0;
    keyboard_cursor_row = 0;

    request_state_change((new_high_score_position >= 0) ? GAME_STATE_NEW_HIGH_SCORE : GAME_STATE_GAME_OVER);
}

void start_frog_jump(int direction) {
    float horizontal_impulse = (frog_stun_timer > 0) ? 1.0f : 1.95f;
    float vertical_impulse = (frog_stun_timer > 0) ? -3.7f : -6.8f;

    frog_velocity_x = horizontal_impulse * direction;
    frog_velocity_y = vertical_impulse;
    is_frog_grounded = 0;
    frog_landing_timer = 0;
    lily_pad_angular_velocity += 0.3f * direction;
    frog_facing_direction = direction;
}

void try_use_tongue() {
    if (is_tongue_active || tongue_cooldown_timer > 0) return;

    int fly_distance = current_fly.is_active ? abs((int)frog_position_x - (int)current_fly.position_x) : 9999;
    int log_distance = current_log.is_active ? abs((int)frog_position_x - (int)current_log.position_x) : 9999;
    int dragonfly_distance = is_dragonfly_active ? abs((int)frog_position_x - (int)dragonfly_position_x) : 9999;
    int target_x;
    int target_y;
    TongueTarget target_type;

    if (is_dragonfly_active && dragonfly_distance <= fly_distance && dragonfly_distance <= log_distance) {
        target_x = (int)dragonfly_position_x;
        target_y = (int)dragonfly_position_y;
        target_type = TONGUE_TARGET_DRAGONFLY;
    } else if (current_fly.is_active && fly_distance <= log_distance) {
        target_x = (int)current_fly.position_x;
        target_y = (int)current_fly.position_y;
        target_type = TONGUE_TARGET_FLY;
    } else {
        target_x = (int)current_log.position_x;
        target_y = (int)current_log.position_y;
        target_type = TONGUE_TARGET_LOG;
    }

    int target_direction = target_x - (int)frog_position_x;
    if ((frog_facing_direction == 1 && target_direction < -40) ||
        (frog_facing_direction == -1 && target_direction > 40)) {
        tongue_cooldown_timer = 10;
        return;
    }

    is_tongue_active = 1;
    tongue_animation_timer = 6;
    tongue_target_x = target_x;
    tongue_target_y = target_y;

    if (target_type == TONGUE_TARGET_DRAGONFLY) {
        add_score(30);
        show_score_popup(30, tongue_target_x - 8, tongue_target_y - 8, 244);
        spawn_water_splashes(dragonfly_position_x, dragonfly_position_y, 14);
        play_collect_sound(0);
        slow_motion_timer = 300;
        is_dragonfly_active = 0;
        tongue_cooldown_timer = 0;
    } else if (target_type == TONGUE_TARGET_FLY) {
        add_score(10);
        show_score_popup(10, tongue_target_x - 6, tongue_target_y - 6, 252);
        spawn_water_splashes(current_fly.position_x, current_fly.position_y, 7);
        play_collect_sound(1);
        lily_pad_angular_velocity *= 0.40f;
        tongue_cooldown_timer = 0;
        lives = (lives < MAX_LIVES) ? lives + 1 : MAX_LIVES;
        current_fly.position_x = (float)(40 + (rand() % 240));
        current_fly.position_y = (float)(30 + (rand() % 30));
    } else if (current_log.position_y > 0 && current_log.position_y < 140) {
        add_score(2);
        show_score_popup(2, tongue_target_x - 5, tongue_target_y - 6, 245);
        current_log.position_x = (float)(80 + (rand() % 160));
        current_log.position_y = 0;
        tongue_cooldown_timer = 20;
    } else {
        tongue_cooldown_timer = 20;
    }
}

/* --- INPUT --- */
void handle_key_press(int key_code) {
    if (game_state == GAME_STATE_ABOUT) {
        request_state_change(GAME_STATE_MENU);
        return;
    }

    if (key_code == VK_ESCAPE) {
        DestroyWindow(window_handle);
        return;
    }

    if (key_code == 'M' || key_code == 'm') {
        is_music_paused = !is_music_paused; 
        if (is_music_paused && playing_note > 0) {
            stop_banjo_note(playing_note);
            playing_note = 0;
        }
        return; 
    }

    if (key_code == 'S' || key_code == 's') {
        are_sound_effects_paused = !are_sound_effects_paused; 
        if (are_sound_effects_paused) {
            stop_buzz_sound();
        } else {
            start_buzz_sound();
        }
        return;
    }

    if (game_state == GAME_STATE_MENU) {
        if (key_code == VK_UP || key_code == VK_DOWN) {
            selected_frog_color = !selected_frog_color;
        } else if (key_code == 'A' || key_code == 'a') {
            request_state_change(GAME_STATE_ABOUT);
        } else if (key_code == VK_RETURN || key_code == VK_SPACE) {
            request_state_change(GAME_STATE_PLAYING);
            new_high_score_position = -1;
            pending_high_score = 0;
        }
    }
    else if (game_state == GAME_STATE_PLAYING) {
        /* Input remains locked until the opening simulation starts. */
        if (GetTickCount() < round_start_unlock_time) return;

        if (is_frog_grounded && (key_code == VK_LEFT || key_code == VK_RIGHT || key_code == VK_SPACE)) {
            if (!are_sound_effects_paused) play_croak_sound();
        }

        if (is_frog_grounded && key_code == VK_LEFT) start_frog_jump(-1);
        if (is_frog_grounded && key_code == VK_RIGHT) start_frog_jump(1);
        if (key_code == VK_SPACE) try_use_tongue();
    }
    else if (game_state == GAME_STATE_GAME_OVER) {
        if (GetTickCount() < game_over_input_unlock_time) return;
        if (key_code == VK_RETURN || key_code == VK_SPACE) {
            request_state_change(GAME_STATE_MENU);
        }
    }
    else if (game_state == GAME_STATE_NEW_HIGH_SCORE) {
        if (GetTickCount() < game_over_input_unlock_time) return;

        if (new_high_score_position != -1) {
            if (key_code == VK_UP) {
                keyboard_cursor_row--;
                if (keyboard_cursor_row < 0) keyboard_cursor_row = HIGH_SCORE_KEYBOARD_ROW_COUNT - 1;
            }
            else if (key_code == VK_DOWN) {
                keyboard_cursor_row++;
                if (keyboard_cursor_row >= HIGH_SCORE_KEYBOARD_ROW_COUNT) keyboard_cursor_row = 0;
            }
            else if (key_code == VK_LEFT) {
                keyboard_cursor_column--;
                if (keyboard_cursor_column < 0) keyboard_cursor_column = HIGH_SCORE_KEYBOARD_COLUMN_COUNT - 1;
            }
            else if (key_code == VK_RIGHT) {
                keyboard_cursor_column++;
                if (keyboard_cursor_column >= HIGH_SCORE_KEYBOARD_COLUMN_COUNT) keyboard_cursor_column = 0;
            }
            else if (key_code == VK_SPACE || key_code == VK_RETURN) {
                char selected_letter = high_score_keyboard[keyboard_cursor_row][keyboard_cursor_column];

                if (selected_letter == '<') {
                    if (initials_cursor_index > 0) {
                        initials_cursor_index--;
                        pending_initials[initials_cursor_index] = ' ';
                    }
                } else {
                    if (initials_cursor_index < INITIALS_LENGTH) {
                        pending_initials[initials_cursor_index] = selected_letter;
                        initials_cursor_index++;
                        
                        if (initials_cursor_index == INITIALS_LENGTH) {
                            confirm_new_high_score();

                            new_high_score_position = -1;
                            request_state_change(GAME_STATE_MENU);
                            initials_cursor_index = 0;
                            keyboard_cursor_column = 0;
                            keyboard_cursor_row = 0;
                        }
                    }
                }
            }
        } else {
            if (key_code == VK_RETURN || key_code == VK_SPACE) {
                request_state_change(GAME_STATE_MENU);
            }
        }
    }
}

/* --- WIN32 ENTRY POINT --- */
LRESULT CALLBACK WindowProc(HWND window_handle, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT paint_state;
            BeginPaint(window_handle, &paint_state);
            EndPaint(window_handle, &paint_state);
            return 0;
        }
        case WM_DESTROY:
            game_is_running = 0;
            PostQuitMessage(0);
            return 0;
        case WM_KEYDOWN:
            handle_key_press((int)wParam);
            return 0;
    }
    return DefWindowProc(window_handle, uMsg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    (void)hPrevInstance;
    (void)lpCmdLine;
    (void)nCmdShow;

    SetProcessDPIAware();

    WNDCLASS wc = {0};
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = "LillyFlipClass";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIcon(hInstance, "GAME_ICON");
    wc.style = CS_OWNDC; 
    RegisterClass(&wc);

    DWORD window_style = WS_OVERLAPPEDWINDOW;
    RECT initial_window_rectangle = {0, 0, SCREEN_WIDTH, SCREEN_HEIGHT};
    AdjustWindowRect(&initial_window_rectangle, window_style, FALSE);

    window_handle = CreateWindowEx(0, "LillyFlipClass", "Lilly & Flip - Native Windows",
                          window_style | WS_VISIBLE, CW_USEDEFAULT, CW_USEDEFAULT,
                          initial_window_rectangle.right - initial_window_rectangle.left,
                          initial_window_rectangle.bottom - initial_window_rectangle.top,
                          NULL, NULL, hInstance, NULL);

    window_device_context = GetDC(window_handle);

    memset(&bitmap_info, 0, sizeof(bitmap_info));
    bitmap_info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bitmap_info.bmiHeader.biWidth = SCREEN_WIDTH;
    bitmap_info.bmiHeader.biHeight = -SCREEN_HEIGHT;
    bitmap_info.bmiHeader.biPlanes = 1;
    bitmap_info.bmiHeader.biBitCount = 24; 
    bitmap_info.bmiHeader.biCompression = BI_RGB;

    initialize_game();

    LARGE_INTEGER frequency;
    LARGE_INTEGER start_time, end_time;
    QueryPerformanceFrequency(&frequency);

    MSG msg;
    while (game_is_running) {
        QueryPerformanceCounter(&start_time);

        while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                game_is_running = 0;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }

        if (!game_is_running) break;

        update_music();

        if (game_state == GAME_STATE_MENU) {
            draw_menu();
        }
        else if (game_state == GAME_STATE_PLAYING) {
            update_game();
            draw_game_scene();
            
            if (frog_is_alive == 0) {
                start_game_over_flow();
            }
        }
        else if (game_state == GAME_STATE_GAME_OVER || game_state == GAME_STATE_NEW_HIGH_SCORE) {
            draw_game_over_screen();
        }
        else if (game_state == GAME_STATE_ABOUT) {
            draw_about_screen();
        }

        static RGBTRIPLE buffer_rgb[SCREEN_PIXEL_COUNT];
        int i;
        for (i = 0; i < SCREEN_PIXEL_COUNT; i++) {
            unsigned char idx = screen_buffer[i];
            buffer_rgb[i].rgbtRed   = (unsigned char)(vga_palette[idx].rgbRed * fade_alpha);
            buffer_rgb[i].rgbtGreen = (unsigned char)(vga_palette[idx].rgbGreen * fade_alpha);
            buffer_rgb[i].rgbtBlue  = (unsigned char)(vga_palette[idx].rgbBlue * fade_alpha);
        }

        if (fade_state == 1) {
            fade_alpha -= 0.08f;
            if (fade_alpha <= 0.0f) {
                fade_alpha = 0.0f;
                game_state = (GameState)pending_game_state;
                
                /* Initialize the round while the screen is fully dark. */
                if (game_state == GAME_STATE_PLAYING) {
                    reset_round_state();
                } else if (game_state == GAME_STATE_MENU) {
                    start_buzz_sound();
                }
                
                fade_state = 2;
            }
        } else if (fade_state == 2) {
            fade_alpha += 0.08f;
            if (fade_alpha >= 1.0f) {
                fade_alpha = 1.0f;
                fade_state = 0;
            }
        }

        RECT rect;
        GetClientRect(window_handle, &rect);

        int client_width = rect.right - rect.left;
        int client_height = rect.bottom - rect.top;
        int frame_origin_x = (client_width - SCREEN_WIDTH) / 2;
        int frame_origin_y = (client_height - SCREEN_HEIGHT) / 2;
        
        int shake_offset_x = 0;
        int shake_offset_y = 0;
        if (screen_shake_remaining_frames > 0) {
            shake_offset_x = ((rand() % 6) - 3) * NATIVE_SCALE;
            shake_offset_y = ((rand() % 6) - 3) * NATIVE_SCALE;
            screen_shake_remaining_frames--;
        }

        int frame_left = frame_origin_x + shake_offset_x;
        int frame_top = frame_origin_y + shake_offset_y;
        int frame_right = frame_left + SCREEN_WIDTH;
        int frame_bottom = frame_top + SCREEN_HEIGHT;

        if (frame_top > 0)
            PatBlt(window_device_context, 0, 0, client_width, frame_top, BLACKNESS);
        if (frame_bottom < client_height)
            PatBlt(window_device_context, 0, frame_bottom, client_width,
                   client_height - frame_bottom, BLACKNESS);

        int visible_frame_top = frame_top < 0 ? 0 : frame_top;
        int visible_frame_bottom = frame_bottom > client_height ? client_height : frame_bottom;
        int visible_frame_height = visible_frame_bottom - visible_frame_top;

        if (visible_frame_height > 0) {
            if (frame_left > 0)
                PatBlt(window_device_context, 0, visible_frame_top, frame_left,
                       visible_frame_height, BLACKNESS);
            if (frame_right < client_width)
                PatBlt(window_device_context, frame_right, visible_frame_top,
                       client_width - frame_right, visible_frame_height, BLACKNESS);
        }

        SetDIBitsToDevice(window_device_context,
                          frame_left, frame_top,
                          SCREEN_WIDTH, SCREEN_HEIGHT,
                          0, 0, 0, SCREEN_HEIGHT,
                          buffer_rgb, &bitmap_info, DIB_RGB_COLORS);

        QueryPerformanceCounter(&end_time);
        double elapsed_ms = (double)(end_time.QuadPart - start_time.QuadPart) * 1000.0 / frequency.QuadPart;
        int sleep_time = (int)(16.666 - elapsed_ms);
        
        if (sleep_time > 0) {
            Sleep(sleep_time);
        }
    }

    ReleaseDC(window_handle, window_device_context);
    shutdown_game();
    return 0;
}
