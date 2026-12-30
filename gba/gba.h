#ifndef GBA_H
#define GBA_H
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32;
typedef signed char s8; typedef short s16; typedef int s32; typedef long long s64;
#define REG16(a) (*(volatile u16 *)(0x04000000 + (a)))
#define REG32(a) (*(volatile u32 *)(0x04000000 + (a)))
#ifdef PORT
#define IWRAM
#define EWRAM
#else
#define IWRAM __attribute__((section(".iwram"), target("arm"), noinline))
#define EWRAM __attribute__((section(".ewram")))
#endif
enum { KEY_A = 1, KEY_B = 2, KEY_SELECT = 4, KEY_START = 8, KEY_RIGHT = 16, KEY_LEFT = 32,
       KEY_UP = 64, KEY_DOWN = 128, KEY_R = 256, KEY_L = 512 };

typedef struct { int vertex_count; int vertex_x[7]; int vertex_y[7]; unsigned char color; } RenderShape;
typedef struct { int x0, y0, x1, y1; unsigned char color; } ScreenLine;
typedef struct { u16 note, duration_ms; } MusicNote;

/* assets.c (gerado) */
extern const u16 game_palette[256];
extern const unsigned char font_5x7[44][7];
extern const s16 frog_idle[], frog_jump[], croc_shape[], sin_table[256];
extern const u32 reciprocal[512];
extern const RenderShape background_plants[]; extern const int background_plant_count;
extern const ScreenLine background_lines[];   extern const int background_line_count;
extern const MusicNote music[]; extern const int music_length;
extern const MusicNote music_night[]; extern const int music_night_length;
extern const s8 *const note_sample[128];
extern const s8 snd_buzz[], snd_hit[], snd_collect[], snd_rare[], snd_croak[];
extern const s8 snd_warn[], snd_plop[], snd_screech[], snd_bloop[], snd_power[], snd_growl[], snd_whoosh[];

/* video.c - coordenadas de tela, salvo indicacao */
#define SCREEN_W 240
#define SCREEN_H 160
extern u16 *draw_page; extern int clip_bottom;
void pixel(int x, int y, int c);
void fill(int x0, int y0, int x1, int y1, int c);         /* x1,y1 exclusivos */
void line(int x0, int y0, int x1, int y1, int c);
void polygon(const int *x, const int *y, int n, int c);   /* convexo */
void text(int x, int y, const char *s, int c);
void text_center(int y, const char *s, int c);
int text_width(const char *s);

/* audio.c */
enum { SFX_CROAK, SFX_HIT, SFX_COLLECT, SFX_RARE, SFX_WARN, SFX_PLOP, SFX_SCREECH, SFX_BLOOP, SFX_POWER, SFX_GROWL, SFX_WHOOSH, SFX_COUNT };
extern volatile int music_paused, sfx_paused;
void audio_init(void); void audio_vblank(void);
void play_sfx(int id); void set_buzz(int on); void set_music(int night);
#endif
