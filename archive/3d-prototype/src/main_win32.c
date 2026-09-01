#include <windows.h>
#include <math.h>
#include <stdlib.h>
#include <time.h>
#include "models.h"
#include "engine.h"

int game_running = 1;
float angulo_global = 0.0f;
float cam_pitch = -0.10f;
float cam_yaw   = -0.4f;
float target_cam_yaw = -0.4f;

// --- SISTEMA DE EFEITOS ESPECIAIS ---
int screen_shake_frames = 0;
int slow_mo_timer = 0;

// Controle de animação da língua
float tongue_scale = 1.0f;
int tongue_state = 0; // 0 = Parada, 1 = Esticando, -1 = Retraindo

// Sapo posicionado ligeiramente para trás para gerar leve desequilíbrio inicial
float sapo_x = 0.0f;
float sapo_y = 0.13f;
float sapo_z = -2.35f; 
int vidas = 5;
int score = 0;
float sapo_slide_vel = 0.0f;

// Física da Vitória-Régia
float lilly_rot_x = 0.0f, lilly_rot_z = 0.0f;
float lilly_vel_x = 0.0f, lilly_vel_z = 0.0f;
float lilly_y = 0.03f;
float lilly_z = -2.0f; 
float lilly_vel_y = 0.0f;   

// Variáveis para simular o acúmulo de peso (A gangorra mortal da V1)
float lilly_peso_acumulado_x = 0.0f;
float lilly_peso_acumulado_z = 0.0f;

#define MAIN_LILLY_X_OFFSET 0.0f

// Novos estados de movimento e Splash
float sapo_rot_y = -1.5708f;       
float target_rot_y = -1.5708f;    
float sapo_flexao = 0.0f;      
float pulo_tempo = 0.0f;       
float sapo_jump_dist = 1.0f;   
int sapo_estado = 0;           // 0: Parado, 1: Virando, 2: Pulando, 3: Caindo na água
float wave_energy = 0.0f;
float ripple_trigger_time = -10.0f;
float ripple_elapsed_time = 0.0f;
float ripple_strength = 0.0f;
float ripple_x = 0.0f;        
float ripple_z = -2.0f;       
int sapo_splash_triggered = 0;

// --- SISTEMA DE MOSCAS E OBJETOS ---
#define MAX_FLIES 5
#define MAX_LOTUS 2   
#define MAX_TABOAS 2  
#define MAX_LOGS 12   

typedef struct {
    int type; // 0: Lotus, 1: Taboa, 2: Log
    float x, z;
    float y;
    float rot_x, rot_z;
    float vel_y;
    float vel_x, vel_z; 
    float phase;
    int variation; 
    float radius;       
    float rot_y;        
    float vel_rot_y;    
    int health;       
} SceneObject;

SceneObject scene_objects[MAX_LOTUS + MAX_TABOAS + MAX_LOGS];

typedef struct {
    float x, y, z;
    float phase;
    int active;
    int type; // 0 = Mosca Normal, 1 = Mosca Dourada (Slow Mo)
} Fly;

Fly flies[MAX_FLIES];

#define WATER_RES_X 48 
#define WATER_RES_Z 48 
#define WATER_VERTICES_COUNT (WATER_RES_X * WATER_RES_Z)
#define WATER_FACES_COUNT ((WATER_RES_X - 1) * (WATER_RES_Z - 1) * 2)

typedef struct {
    float vertices[WATER_VERTICES_COUNT][3];
    Face3D faces[WATER_FACES_COUNT];
} WaterMesh;

WaterMesh water_mesh;

// --- MALHA DO CÉU (SKY DOME) ---
#define SKY_RES_X 10
#define SKY_RES_Y 6
#define SKY_VERTICES_COUNT (SKY_RES_X * SKY_RES_Y)
#define SKY_FACES_COUNT ((SKY_RES_X - 1) * (SKY_RES_Y - 1) * 2)

typedef struct {
    float vertices[SKY_VERTICES_COUNT][3];
    Face3D faces[SKY_FACES_COUNT];
} SkyMesh;

SkyMesh sky_mesh;

#define MAIN_LILLY_COLLISION_RADIUS 1.6f

static void ResolveMainLillyCollision(SceneObject *object) {
    float dx = object->x - MAIN_LILLY_X_OFFSET; 
    float dz = object->z - lilly_z;
    float distance = sqrtf(dx * dx + dz * dz);
    float minimumDistance = MAIN_LILLY_COLLISION_RADIUS + object->radius;

    if (distance >= minimumDistance) return;

    float nx = 1.0f, nz = 0.0f;
    if (distance > 0.001f) {
        nx = dx / distance;
        nz = dz / distance;
    } else if (fabsf(object->vel_x) + fabsf(object->vel_z) > 0.001f) {
        float velocityLength = sqrtf(object->vel_x * object->vel_x + object->vel_z * object->vel_z);
        nx = object->vel_x / velocityLength;
        nz = object->vel_z / velocityLength;
    }

    float overlap = minimumDistance - distance + 0.02f;
    object->x += nx * overlap;
    object->z += nz * overlap;

    float velocityAlongNormal = object->vel_x * nx + object->vel_z * nz;
    if (velocityAlongNormal < 0.0f) {
        float impulse = -1.8f * velocityAlongNormal;
        object->vel_x += nx * impulse;
        object->vel_z += nz * impulse;
        object->vel_rot_y += nz * impulse * 1.5f;

        // Pancada forte na vitória-régia
        lilly_rot_z += nx * 0.35f; 
        lilly_rot_x += nz * 0.15f; 

        // Dispara o Screen Shake na batida
        screen_shake_frames = 12;

        if (sapo_estado == 0) {
            sapo_slide_vel -= nx * 4.0f; 
        }
    }
}

#define MOON_CAMERA_X      6.4f
#define MOON_CAMERA_Y      4.69f
#define MOON_CAMERA_Z    -12.0f
#define MOON_PARALLAX      0.0f
#define MOON_RENDER_SCALE 60.0f

typedef struct { int x, y, size, phase; } SkyStar;

static const SkyStar sky_stars[] = {
    { 45,  90, 2,  1}, { 96, 170, 1,  4}, {145,  55, 2,  8},
    {190, 245, 2,  2}, {235, 115, 1, 11}, {285, 185, 2,  6},
    {332,  70, 1,  9}, {380, 275, 2,  3}, {425, 145, 1, 13},
    {472,  48, 2,  7}, {518, 215, 1, 10}, {565, 105, 2,  5},
    {610, 285, 1, 12}, {655, 165, 2,  0}, {700,  65, 1, 14},
    {742, 245, 2,  4}, {805, 115, 1,  9}, {865, 205, 2,  1},
    {925,  72, 1,  6}, {970, 300, 2, 11}, { 75, 330, 1,  5},
    {300, 350, 1,  3}, {535, 330, 2,  8}, {900, 355, 1, 13}
};

static int BlendChannel(int from, int to, float amount) {
    return (int)(from + (to - from) * amount);
}

static float GetMoonCameraX(void) {
    return MOON_CAMERA_X + (cam_yaw - 0.4f) * MOON_PARALLAX;
}

static void FillLowPolyPolygon(HDC hdc, const POINT *points, int count, int r, int g, int b) {
    HBRUSH brush = CreateSolidBrush(RGB(r, g, b));
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(r, g, b));
    HGDIOBJ oldBrush = SelectObject(hdc, brush);
    HGDIOBJ oldPen = SelectObject(hdc, pen);
    Polygon(hdc, points, count);
    SelectObject(hdc, oldBrush);
    SelectObject(hdc, oldPen);
    DeleteObject(brush);
    DeleteObject(pen);
}

void DrawSunsetSky(HDC hdc, int width, int height) {
    const int horizon = (int)(height * 0.57f);
    const int bandHeight = 3;
    for (int y = 0; y < horizon; y += bandHeight) {
        float t = (float)y / (float)horizon;
        int r, g, b;
        if (t < 0.55f) {
            float k = t / 0.55f;
            r = BlendChannel(9, 51, k);  g = BlendChannel(16, 38, k); b = BlendChannel(48, 88, k);
        } else if (t < 0.84f) {
            float k = (t - 0.55f) / 0.29f;
            r = BlendChannel(51, 158, k); g = BlendChannel(38, 54, k); b = BlendChannel(88, 72, k);
        } else {
            float k = (t - 0.84f) / 0.16f;
            r = BlendChannel(158, 244, k); g = BlendChannel(54, 92, k); b = BlendChannel(72, 42, k);
        }
        RECT band = {0, y, width, y + bandHeight};
        HBRUSH brush = CreateSolidBrush(RGB(r, g, b));
        FillRect(hdc, &band, brush);
        DeleteObject(brush);
    }

    for (int y = horizon - 18; y < horizon; y += bandHeight) {
        float t = (float)(y - (horizon - 18)) / 18.0f;
        int r = BlendChannel(180, 72, t);
        int g = BlendChannel(62, 84, t);
        int b = BlendChannel(78, 118, t);
        RECT band = {0, y, width, y + bandHeight};
        HBRUSH brush = CreateSolidBrush(RGB(r, g, b));
        FillRect(hdc, &band, brush);
        DeleteObject(brush);
    }

    for (int i = 0; i < (int)(sizeof(sky_stars) / sizeof(sky_stars[0])); i++) {
        int sx = sky_stars[i].x * width / 1000;
        int sy = sky_stars[i].y * horizon / 1000;
        float pulse = 0.65f + 0.35f * sinf(angulo_global * 2.2f + sky_stars[i].phase);
        int glow = (int)(175 + 80 * pulse);
        int radius = sky_stars[i].size + (pulse > 0.88f ? 1 : 0);
        HBRUSH star = CreateSolidBrush(RGB(glow, glow, 255));
        HGDIOBJ oldBrush = SelectObject(hdc, star);
        Ellipse(hdc, sx - radius, sy - radius, sx + radius + 1, sy + radius + 1);
        SelectObject(hdc, oldBrush);
        DeleteObject(star);
    }
}

void DrawMoonReflection(HDC hdc, int width, int height) {
    int horizon = (int)(height * 0.57f);
    float moonScreenX = GetMoonCameraX();
    int center = width / 2 + (int)(moonScreenX * MOON_RENDER_SCALE);
    for (int row = 0; row < 19; row++) {
        float progress = (float)row / 19.0f;
        float waveA = sinf(angulo_global * 3.4f + row * 1.27f);
        float waveB = sinf(angulo_global * 2.1f - row * 2.41f);
        int y = horizon + 15 + row * row * 2 + (int)(waveB * (1.0f + progress * 3.0f));
        int halfWidth = (int)(5 + progress * 48 + waveA * (2.0f + progress * 8.0f));
        int drift = (int)(waveA * (5.0f + progress * 16.0f) + waveB * (2.0f + progress * 7.0f));
        int heightFacet = 3 + row / 5 + (waveB > 0.45f ? 1 : 0);
        POINT facet[4] = {
            {center + drift - halfWidth, y}, {center + drift + halfWidth, y + 1},
            {center + drift + halfWidth - 7, y + heightFacet}, {center + drift - halfWidth + 5, y + heightFacet - 1}
        };
        int shade = (int)(210 - progress * 95 + waveA * 13.0f);
        HBRUSH reflection = CreateSolidBrush(RGB(shade, shade + 8, shade + 35));
        HPEN pen = CreatePen(PS_SOLID, 1, RGB(shade, shade + 8, shade + 35));
        HGDIOBJ oldBrush = SelectObject(hdc, reflection);
        HGDIOBJ oldPen = SelectObject(hdc, pen);
        Polygon(hdc, facet, 4);
        SelectObject(hdc, oldBrush);
        SelectObject(hdc, oldPen);
        DeleteObject(reflection);
        DeleteObject(pen);
    }
}

void InitSkyGrid() {
    int v_idx = 0;
    float radius = 25.0f;
    for (int y_i = 0; y_i < SKY_RES_Y; y_i++) {
        float v_frac = (float)y_i / (SKY_RES_Y - 1);
        float y_val = -0.3f + v_frac * 12.0f; 
        float current_radius = radius * (1.0f - v_frac * 0.15f);

        for (int x_i = 0; x_i < SKY_RES_X; x_i++) {
            float u_frac = (float)x_i / (SKY_RES_X - 1);
            float angle = -2.35f + u_frac * 4.7f; 

            sky_mesh.vertices[v_idx][0] = sinf(angle) * current_radius;
            sky_mesh.vertices[v_idx][1] = y_val;
            sky_mesh.vertices[v_idx][2] = lilly_z - cosf(angle) * current_radius;
            v_idx++;
        }
    }

    int f_idx = 0;
    for (int y_i = 0; y_i < SKY_RES_Y - 1; y_i++) {
        for (int x_i = 0; x_i < SKY_RES_X - 1; x_i++) {
            int p0 = x_i + (y_i * SKY_RES_X);
            int p1 = (x_i + 1) + (y_i * SKY_RES_X);
            int p2 = x_i + ((y_i + 1) * SKY_RES_X);
            int p3 = (x_i + 1) + ((y_i + 1) * SKY_RES_X);

            sky_mesh.faces[f_idx].count = 3;
            sky_mesh.faces[f_idx].v[0] = p0;
            sky_mesh.faces[f_idx].v[1] = p2;
            sky_mesh.faces[f_idx].v[2] = p1;
            f_idx++;

            sky_mesh.faces[f_idx].count = 3;
            sky_mesh.faces[f_idx].v[0] = p1;
            sky_mesh.faces[f_idx].v[1] = p3;
            sky_mesh.faces[f_idx].v[2] = p2;
            f_idx++;
        }
    }
}

void InitWaterGrid() {
    float width_x = 50.0f; 
    float depth_z = 40.0f; 
    float start_x = -25.0f;
    float start_z = -30.0f;  

    int v_idx = 0;
    for (int z = 0; z < WATER_RES_Z; z++) {
        for (int x = 0; x < WATER_RES_X; x++) {
            float fx = start_x + (x / (float)(WATER_RES_X - 1)) * width_x;
            float fz = start_z + (z / (float)(WATER_RES_Z - 1)) * depth_z;
            
            water_mesh.vertices[v_idx][0] = fx;
            water_mesh.vertices[v_idx][1] = -0.22f; 
            water_mesh.vertices[v_idx][2] = fz;
            v_idx++;
        }
    }

    int f_idx = 0;
    for (int z = 0; z < WATER_RES_Z - 1; z++) {
        for (int x = 0; x < WATER_RES_X - 1; x++) {
            int p0 = x + (z * WATER_RES_X);
            int p1 = (x + 1) + (z * WATER_RES_X);
            int p2 = x + ((z + 1) * WATER_RES_X);
            int p3 = (x + 1) + ((z + 1) * WATER_RES_X);

            water_mesh.faces[f_idx].count = 3;
            water_mesh.faces[f_idx].v[0] = p0;
            water_mesh.faces[f_idx].v[1] = p1;
            water_mesh.faces[f_idx].v[2] = p2;
            f_idx++;

            water_mesh.faces[f_idx].count = 3;
            water_mesh.faces[f_idx].v[0] = p1;
            water_mesh.faces[f_idx].v[1] = p3;
            water_mesh.faces[f_idx].v[2] = p2;
            f_idx++;
        }
    }
}

static float SampleWaterSurface(float x, float z) {
    float height = -0.22f + sinf(angulo_global * 3.5f + x * 0.7f + z * 0.5f) * 0.065f;

    if (wave_energy > 0.01f) {
        float dx = x - ripple_x;
        float dz = z - ripple_z;
        float distance = sqrtf(dx * dx + dz * dz);
        float waveRadius = ripple_elapsed_time * 7.5f;
        float waveRing = fabsf(distance - waveRadius);
        if (waveRing < 4.5f) {
            height += sinf(waveRing * 7.5f) * wave_energy * 0.09f * (4.5f - waveRing);
        }
    }
    if (height > -0.12f) height = -0.12f;
    if (height < -0.31f) height = -0.31f;
    return height;
}

void UpdateWaterGrid(float deltaTime) {
    int v_idx = 0;
    for (int z = 0; z < WATER_RES_Z; z++) {
        for (int x = 0; x < WATER_RES_X; x++) {
            float vx = water_mesh.vertices[v_idx][0];
            float vz = water_mesh.vertices[v_idx][2];

            float surface_height = SampleWaterSurface(vx, vz);

            float interactive_waves = 0.0f;
            for (int i = 0; i < MAX_LOTUS + MAX_TABOAS + MAX_LOGS; i++) {
                float dx_obj = vx - scene_objects[i].x;
                float dz_obj = vz - scene_objects[i].z;
                float dist_obj = sqrtf(dx_obj * dx_obj + dz_obj * dz_obj);
                
                if (scene_objects[i].type == 2) { 
                    if (dist_obj < 1.8f) {
                        interactive_waves += cosf(angulo_global * 5.0f - dist_obj * 3.0f) * 0.06f * (1.8f - dist_obj);
                    }
                } else if (scene_objects[i].type == 0) { 
                    if (dist_obj < 1.2f) {
                        interactive_waves += sinf(angulo_global * 4.0f - dist_obj * 4.0f) * 0.045f * (1.2f - dist_obj);
                    }
                }
            }

            float dist_lilly_center = sqrtf((vx - MAIN_LILLY_X_OFFSET)*(vx - MAIN_LILLY_X_OFFSET) + (vz - lilly_z)*(vz - lilly_z));
            float lilly_radius = 2.4f; 

            float final_y = surface_height + interactive_waves;

            if (dist_lilly_center < lilly_radius) {
                float limite_agua = lilly_y - 0.05f; 
                if (final_y > limite_agua) {
                    final_y = limite_agua;
                }
            }

            water_mesh.vertices[v_idx][1] = final_y;
            v_idx++;
        }
    }
}

// --- INICIALIZAÇÃO DO JOGO ---
void InitGame() {
    InitSkyGrid();
    InitWaterGrid();
    ripple_x = 0.0f;
    ripple_z = lilly_z;

    srand(time(NULL));
    for (int i = 0; i < MAX_FLIES; i++) {
        flies[i].active = 1;
        flies[i].x = MAIN_LILLY_X_OFFSET - 2.5f + (i * 1.2f); 
        flies[i].y = 1.2f + ((i % 2) * 0.4f);
        flies[i].z = -0.5f + ((i * 0.3f));
        flies[i].phase = (float)i * 1.5f;
        flies[i].type = (i == 0) ? 1 : 0; // A primeira já nasce dourada!
    }

    int total_static = MAX_LOTUS + MAX_TABOAS;

    for (int i = 0; i < total_static; i++) {
        float angle;
        float radius = 4.2f + ((float)(i % 3) * 0.7f); 
        
        angle = 3.14159f * 0.35f - (i * 0.35f); 

        scene_objects[i].x = MAIN_LILLY_X_OFFSET + cosf(angle) * radius + 2.0f; 
        scene_objects[i].z = lilly_z + 0.4f + fabsf(sinf(angle)) * 2.5f;

        scene_objects[i].rot_x = 0.0f;
        scene_objects[i].rot_z = 0.0f;
        scene_objects[i].vel_y = 0.0f;
        scene_objects[i].vel_x = 0.0f;
        scene_objects[i].vel_z = 0.0f;
        scene_objects[i].phase = ((float)rand()/(float)RAND_MAX) * 6.0f;
        scene_objects[i].rot_y = 0.0f;
        scene_objects[i].vel_rot_y = 0.0f;

        if (i < MAX_LOTUS) {
            scene_objects[i].type = 0; 
            scene_objects[i].radius = 0.8f;
            scene_objects[i].y = -0.22f; 
        } else {
            scene_objects[i].type = 1; 
            scene_objects[i].variation = rand() % 2; 
            scene_objects[i].radius = 0.5f;
            scene_objects[i].y = -0.25f; 
        }
    }

    for (int i = total_static; i < total_static + MAX_LOGS; i++) {
        scene_objects[i].type = 2; 
        scene_objects[i].variation = rand() % 2; 
        scene_objects[i].y = -0.25f; 
        scene_objects[i].radius = (scene_objects[i].variation == 0) ? 0.8f : 1.1f;
        
        scene_objects[i].vel_x = 0.85f + (((float)rand()/(float)RAND_MAX) * 0.3f);
        scene_objects[i].vel_z = (((float)rand()/(float)RAND_MAX) * 0.6f - 0.3f); 
        
        scene_objects[i].rot_y = ((float)rand()/(float)RAND_MAX) * 6.28f; 
        scene_objects[i].vel_rot_y = ((float)rand()/(float)RAND_MAX) * 0.5f - 0.25f;
        scene_objects[i].health = 2; 
        
        float index_offset = (float)(i - total_static);
        scene_objects[i].x = -6.0f - (index_offset * 3.0f) - (((float)rand()/(float)RAND_MAX) * 2.0f);
        scene_objects[i].z = lilly_z + (((float)rand()/(float)RAND_MAX) * 4.0f - 2.0f); 
        scene_objects[i].phase = ((float)rand()/(float)RAND_MAX) * 6.0f;
    }
}

// --- LÓGICA DO JOGO ---
void UpdateGame(float deltaTime) {
    angulo_global += 1.0f * deltaTime; 
    if (angulo_global > 6.28318f) angulo_global -= 6.28318f;

    if (slow_mo_timer > 0) slow_mo_timer--;
    float log_deltaTime = (slow_mo_timer > 0) ? deltaTime * 0.35f : deltaTime;

    // Amortecimento do tilt (inclinação) da vitória-régia
    lilly_rot_x -= lilly_rot_x * 3.5f * deltaTime;
    lilly_rot_z -= lilly_rot_z * 3.5f * deltaTime;

    float ambient_rot_x = cosf(angulo_global * 2.0f) * 0.025f;
    float ambient_rot_z = sinf(angulo_global * 2.3f) * 0.025f;

    // === 1. EFEITO GANGORRA DA V1 (ACÚMULO DE PESO INVERTIDO) ===
    if (sapo_estado == 0 || sapo_estado == 1) {
        lilly_peso_acumulado_z -= (sapo_x) * 0.8f * deltaTime;               
        lilly_peso_acumulado_x += (sapo_z - lilly_z) * 0.8f * deltaTime;     
    } else {
        lilly_peso_acumulado_x -= lilly_peso_acumulado_x * 4.0f * deltaTime;
        lilly_peso_acumulado_z -= lilly_peso_acumulado_z * 4.0f * deltaTime;
    }

    float target_rot_x = ambient_rot_x + lilly_peso_acumulado_x;
    float target_rot_z = ambient_rot_z + lilly_peso_acumulado_z;

    float lilly_k = 25.0f; 
    float lilly_c = 4.0f;  
    float acc_x = -lilly_k * (lilly_rot_x - target_rot_x) - lilly_c * lilly_vel_x;
    float acc_z = -lilly_k * (lilly_rot_z - target_rot_z) - lilly_c * lilly_vel_z;
    lilly_vel_x += acc_x * deltaTime;
    lilly_vel_z += acc_z * deltaTime;
    lilly_rot_x += lilly_vel_x * deltaTime;
    lilly_rot_z += lilly_vel_z * deltaTime;

    // === CAPOTAMENTO (Flip) ===
    if (sapo_estado == 0 || sapo_estado == 1) {
        if (fabsf(lilly_rot_x) > 0.45f || fabsf(lilly_rot_z) > 0.45f) {
            sapo_estado = 3; 
            pulo_tempo = 0.0f;
            screen_shake_frames = 25; 
            lilly_vel_x += (lilly_rot_x > 0 ? 5.0f : -5.0f); 
            lilly_vel_z += (lilly_rot_z > 0 ? 5.0f : -5.0f);
            lilly_peso_acumulado_x = 0.0f;
            lilly_peso_acumulado_z = 0.0f;
        }
    }

    float lilly_rest_y = 0.03f + sinf(angulo_global * 2.5f) * 0.01f;
    float lilly_k_y = 40.0f;    
    float lilly_c_y = 5.0f;    
    
    float acc_y = -lilly_k_y * (lilly_y - lilly_rest_y) - lilly_c_y * lilly_vel_y;
    lilly_vel_y += acc_y * deltaTime;
    lilly_y += lilly_vel_y * deltaTime;

    if (lilly_y < -0.05f) {
        lilly_y = -0.05f;      
        lilly_vel_y = 0.0f;    
    }

    if (sapo_estado == 0) {
        sapo_x += sapo_slide_vel * deltaTime;
        sapo_slide_vel -= sapo_slide_vel * 5.0f * deltaTime; 

        sapo_y = (lilly_y + 0.10f) + (sapo_x * lilly_rot_z) + ((sapo_z - lilly_z) * lilly_rot_x);

        if (sapo_x > 1.2f || sapo_x < -1.2f) {
            sapo_estado = 3; 
            pulo_tempo = 0.0f;
            sapo_splash_triggered = 0;
            lilly_peso_acumulado_x = 0.0f;
            lilly_peso_acumulado_z = 0.0f;
        }
    }

    // --- LÓGICA DAS MOSCAS ---
    for (int i = 0; i < MAX_FLIES; i++) {
        if (flies[i].active) {
            flies[i].phase += deltaTime * 1.5f;
            
            if (flies[i].type == 1) {
                float amplitude_x = 6.0f;
                float amplitude_z = 3.5f;
                flies[i].x = MAIN_LILLY_X_OFFSET + sinf(flies[i].phase * 1.5f) * amplitude_x;
                flies[i].z = lilly_z + cosf(flies[i].phase * 1.2f) * amplitude_z;
            } else {
                float amplitude_x = 3.0f + (i * 0.4f);
                float amplitude_z = 1.5f + ((i % 2) * 0.8f);
                flies[i].x = MAIN_LILLY_X_OFFSET + sinf(flies[i].phase * 0.7f + i * 2.4f) * amplitude_x;
                flies[i].z = lilly_z + cosf(flies[i].phase * 0.5f + i * 1.8f) * amplitude_z;
            }
        } else {
            flies[i].active = 1;
            flies[i].phase = (float)(rand() % 10);
            flies[i].y = 0.9f + ((float)(rand() % 50) / 100.0f);
            flies[i].type = ((rand() % 100) < 15) ? 1 : 0; 
        }
    }

    ripple_elapsed_time += deltaTime;
    wave_energy -= wave_energy * 1.5f * deltaTime;
    if (wave_energy < 0.0f) wave_energy = 0.0f;

    for (int i = 0; i < MAX_LOTUS + MAX_TABOAS + MAX_LOGS; i++) {
        if (scene_objects[i].type == 2) {
            float base_vel_x = 0.85f; 

            scene_objects[i].x += scene_objects[i].vel_x * log_deltaTime;
            scene_objects[i].z += scene_objects[i].vel_z * log_deltaTime;
            scene_objects[i].rot_y += scene_objects[i].vel_rot_y * log_deltaTime;
            
            scene_objects[i].vel_x += (base_vel_x - scene_objects[i].vel_x) * log_deltaTime * 1.5f;
            scene_objects[i].vel_z -= scene_objects[i].vel_z * log_deltaTime * 0.5f; 
            scene_objects[i].vel_rot_y -= scene_objects[i].vel_rot_y * log_deltaTime * 1.5f; 

            float main_leaf_activity = fabsf(lilly_vel_y) * 0.2f + fabsf(lilly_rot_x) * 0.7f + fabsf(lilly_rot_z) * 0.7f;
            float log_dist = sqrtf(scene_objects[i].x * scene_objects[i].x + scene_objects[i].z * scene_objects[i].z);
            float log_wave = sinf(angulo_global * 5.0f - log_dist * 4.0f + scene_objects[i].phase)
                           * (wave_energy + main_leaf_activity) * 0.16f * expf(-log_dist * 0.15f);

            float main_lilly_displacement = lilly_y + 0.10f;
            float target_y = -0.48f + main_lilly_displacement + log_wave;
            float k_lotus = 40.0f;
            float c_lotus = 4.5f;
            float acc_y_lotus = -k_lotus * (scene_objects[i].y - target_y) - c_lotus * scene_objects[i].vel_y;
            scene_objects[i].vel_y += acc_y_lotus * log_deltaTime;
            scene_objects[i].y += scene_objects[i].vel_y * log_deltaTime;
            
            scene_objects[i].rot_x = scene_objects[i].vel_y * 0.12f + log_wave * 0.35f;
            scene_objects[i].rot_z = -scene_objects[i].vel_y * 0.12f + log_wave * 0.35f;

            if (scene_objects[i].x > 8.0f) { 
                scene_objects[i].x = -10.0f - (((float)rand()/(float)RAND_MAX) * 5.0f); 
                scene_objects[i].z = lilly_z + (((float)rand()/(float)RAND_MAX) * 4.0f - 2.0f);
                scene_objects[i].vel_z = (((float)rand()/(float)RAND_MAX) * 0.8f - 0.4f); 
                scene_objects[i].vel_rot_y = ((float)rand()/(float)RAND_MAX) * 1.0f - 0.5f; 
                scene_objects[i].health = 2; 
            }

            ResolveMainLillyCollision(&scene_objects[i]);
        }
    }

    // === 2. COLISÃO DA LÍNGUA (ALCANCE LIMITADO E FÓRMULA CORRETA) ===
    float tongue_speed = 50.0f;
    float max_tongue_length = 4.5f; 
    
    if (tongue_state == 1) {
        tongue_scale += tongue_speed * deltaTime;
        
        float rot_offset = -1.57f;
        float actual_rot = sapo_rot_y + rot_offset;
        float tip_local_x = 1.0f * tongue_scale; 

        // Fórmula precisa sincronizada com a orientação correta do modelo
        float tip_x = (sapo_x + MAIN_LILLY_X_OFFSET) + tip_local_x * cosf(actual_rot);
        float tip_z = sapo_z - tip_local_x * sinf(actual_rot);
        float tip_y = sapo_y + 0.1f;
        
        // Checagem de moscas
        for (int i = 0; i < MAX_FLIES; i++) {
            if (flies[i].active) {
                float fly_y = flies[i].y + (sinf(angulo_global * 4.0f + i) * 0.15f);
                float dx = flies[i].x - tip_x; 
                float dy = fly_y - tip_y; 
                float dz = flies[i].z - tip_z;
                if (sqrtf(dx*dx + dy*dy + dz*dz) < 2.0f) { 
                    flies[i].active = 0;
                    if (flies[i].type == 1) {
                        score += 50;
                        slow_mo_timer = 250; 
                    } else {
                        score += 10;
                        if (vidas < 5) vidas++; 
                    }
                    tongue_state = -1;
                    break;
                }
            }
        }

        // Empurrar os troncos lateralmente
        int total_env = MAX_LOTUS + MAX_TABOAS + MAX_LOGS;
        for (int i = MAX_LOTUS + MAX_TABOAS; i < total_env; i++) {
            float dx = scene_objects[i].x - tip_x; 
            float dz = scene_objects[i].z - tip_z;
            if (sqrtf(dx*dx + dz*dz) < 2.5f) {
                scene_objects[i].health--;
                float side_deflection = (scene_objects[i].z > tip_z) ? 1.5f : -1.5f;
                scene_objects[i].vel_x += cosf(actual_rot) * 1.2f; 
                scene_objects[i].vel_z += side_deflection * 2.0f;
                
                tongue_state = -1; 
                screen_shake_frames = 5; 
                break;
            }
        }

        if (tongue_scale >= max_tongue_length) { tongue_scale = max_tongue_length; tongue_state = -1; }
    } else if (tongue_state == -1) {
        tongue_scale -= (tongue_speed * 1.5f) * deltaTime;
        if (tongue_scale <= 1.0f) { tongue_scale = 1.0f; tongue_state = 0; }
    }

    // --- LÓGICA DE MOVIMENTO E PULO ---
    if (sapo_estado == 1) {
        float rot_speed = 20.0f; 
        if (sapo_rot_y < target_rot_y) {
            sapo_rot_y += rot_speed * deltaTime;
            if (sapo_rot_y >= target_rot_y) { sapo_rot_y = target_rot_y; sapo_estado = 2; pulo_tempo = 0.0f; }
        } else if (sapo_rot_y > target_rot_y) {
            sapo_rot_y -= rot_speed * deltaTime;
            if (sapo_rot_y <= target_rot_y) { sapo_rot_y = target_rot_y; sapo_estado = 2; pulo_tempo = 0.0f; }
        } else {
            sapo_estado = 2; pulo_tempo = 0.0f;
        }
    }
    
    float cam_speed = 10.0f;
    if (cam_yaw < target_cam_yaw) { cam_yaw += cam_speed * deltaTime; if (cam_yaw > target_cam_yaw) cam_yaw = target_cam_yaw; }
    else if (cam_yaw > target_cam_yaw) { cam_yaw -= cam_speed * deltaTime; if (cam_yaw < target_cam_yaw) cam_yaw = target_cam_yaw; }
    
    if (sapo_estado == 2) { 
        pulo_tempo += deltaTime * 2.5f;
        float progress = pulo_tempo * 3.14159f;
        sapo_flexao = sinf(progress);
        sapo_y = (lilly_y + 0.10f) + sinf(progress) * 0.5f;
        sapo_x += sinf(sapo_rot_y) * sapo_jump_dist * deltaTime * 2.0f;
        sapo_z += cosf(sapo_rot_y) * sapo_jump_dist * deltaTime * 2.0f;

        if ((sapo_x * sapo_x + (sapo_z - lilly_z) * (sapo_z - lilly_z)) > 3.24f) { 
            sapo_estado = 3; 
            pulo_tempo = 0.0f;
            sapo_splash_triggered = 0; 
            lilly_peso_acumulado_x = 0.0f; 
            lilly_peso_acumulado_z = 0.0f;
        } else if (pulo_tempo >= 1.0f) {
            sapo_y = lilly_y + 0.10f;
            sapo_flexao = 0.0f; 
            sapo_estado = 0;
            lilly_vel_y -= 1.0f;
        }
    } else if (sapo_estado == 3) { 
        pulo_tempo += deltaTime;
        float gravidade = 15.0f; 
        sapo_y -= 0.5f * gravidade * pulo_tempo * pulo_tempo;
        
        if (sapo_y < -0.8f) {
            vidas--; 
            sapo_x = 0.0f; 
            sapo_y = lilly_y + 0.10f;
            sapo_z = lilly_z - 0.35f; 
            sapo_estado = 0;
            sapo_rot_y = -1.5708f; 
            target_rot_y = -1.5708f;
            lilly_peso_acumulado_x = 0.0f;
            lilly_peso_acumulado_z = 0.0f;
        }
    }
    
    if (vidas <= 0) {
        vidas = 5; score = 0;
        sapo_x = 0.0f; sapo_y = lilly_y + 0.10f; sapo_z = lilly_z - 0.35f; sapo_estado = 0;
    }

    UpdateWaterGrid(deltaTime);
}

void SubmitSky() {
    static int palSky[5][3] = {
        {235, 110, 50},  
        {160, 70, 100},  
        {75, 50, 110},   
        {30, 35, 75},    
        {12, 18, 40}     
    };
    SubmitDeformableObject(sky_mesh.vertices, SKY_VERTICES_COUNT, 
                           sky_mesh.faces, SKY_FACES_COUNT, 
                           0.0f, 0.0f, 0.0f, 120.0f, 0.0f, 0.0f, 0.0f, palSky, 5);
}

void SubmitMoon() {
    static int palMoon[1][3] = {{238, 235, 211}};
    float moonCameraX = GetMoonCameraX();
    float cy = cosf(cam_yaw), sy = sinf(cam_yaw);
    float moonWorldX = moonCameraX * cy - MOON_CAMERA_Z * sy;
    float moonWorldZ = moonCameraX * sy + MOON_CAMERA_Z * cy;
    float moonWorldY = (MOON_CAMERA_Y + MOON_CAMERA_Z * sinf(cam_pitch)) / cosf(cam_pitch);

    SubmitObject(moon_vertices, MOON_VERTICES_COUNT, moon_faces, MOON_FACES_COUNT,
                 moonWorldX, moonWorldY, moonWorldZ, MOON_RENDER_SCALE,
                 0.0f, -cam_yaw, 0.0f, palMoon, 1);
}

void SubmitAgua() {
    static int palAgua[2][3] = {{35, 105, 160}, {25, 75, 120}}; 
    SubmitDeformableObject(water_mesh.vertices, WATER_VERTICES_COUNT, 
                           water_mesh.faces, WATER_FACES_COUNT, 
                           0.0f, 0.0f, 0.0f, 120.0f, 0.0f, 0.0f, 0.0f, palAgua, 2);
    SetLastRenderDepthBias(0.0f);
}

void SubmitCenario() {
    static int palTaboa[2][3] = {{107,142,35}, {139,69,19}};
    static int palLog[2][3] = {{101,67,33}, {139,115,85}};
    static int palLillypad[2][3] = {{34,139,34}, {0,100,0}};
    static int palLotus[3][3] = {{255,182,193}, {255,105,180}, {255,255,255}};
    
    // Paletas das Moscas (Normal vs Dourada)
    static int palFly[2][3] = {{10,10,10}, {135,206,235}};
    static int palGoldenFly[2][3] = {{218,165,32}, {255,215,0}}; 

    int total_env = MAX_LOTUS + MAX_TABOAS + MAX_LOGS;
    SceneObject sorted_objs[MAX_LOTUS + MAX_TABOAS + MAX_LOGS];
    static float deformed_taboa_verts[MAX_TABOAS][1000][3];
    int taboa_draw_index = 0;
    for(int i = 0; i < total_env; i++) {
        sorted_objs[i] = scene_objects[i];
    }

    for(int i = 0; i < total_env - 1; i++) {
        for(int j = 0; j < total_env - i - 1; j++) {
            if(sorted_objs[j].z < sorted_objs[j+1].z) {
                SceneObject temp = sorted_objs[j];
                sorted_objs[j] = sorted_objs[j+1];
                sorted_objs[j+1] = temp;
            }
        }
    }

    for (int i = 0; i < total_env; i++) {
        if (sorted_objs[i].type == 0) { 
            SubmitObject(lotus_vertices, LOTUS_VERTICES_COUNT, lotus_faces, LOTUS_FACES_COUNT, 
                         sorted_objs[i].x, sorted_objs[i].y, sorted_objs[i].z, 
                         120.0f, sorted_objs[i].rot_x, 0.0f, sorted_objs[i].rot_z, palLotus, 3);
        } else if (sorted_objs[i].type == 1) { 
            float (*deformed_verts)[3] = deformed_taboa_verts[taboa_draw_index++];
            const float (*src_verts)[3] = (sorted_objs[i].variation == 0) ? taboa1_vertices : taboa2_vertices;
            int v_count = (sorted_objs[i].variation == 0) ? TABOA1_VERTICES_COUNT : TABOA2_VERTICES_COUNT;
            float wind_wave = (sinf(angulo_global * 0.72f + sorted_objs[i].phase) * 0.72f
                             + sinf(angulo_global * 1.31f + sorted_objs[i].phase * 2.4f) * 0.28f)
                            * (0.045f + sorted_objs[i].variation * 0.008f);
            for(int v = 0; v < v_count; v++) {
                float y = src_verts[v][1];
                float y_norm = (y > 0.0f) ? fminf(y / 1.25f, 1.0f) : 0.0f;
                float bend = y_norm * y_norm * wind_wave;
                deformed_verts[v][0] = src_verts[v][0] + bend;
                deformed_verts[v][1] = y;
                deformed_verts[v][2] = src_verts[v][2];
            }
            SubmitDeformableObject(deformed_verts, v_count, 
                                   (sorted_objs[i].variation == 0) ? taboa1_faces : taboa2_faces, 
                                   (sorted_objs[i].variation == 0) ? TABOA1_FACES_COUNT : TABOA2_FACES_COUNT, 
                                   sorted_objs[i].x, sorted_objs[i].y, sorted_objs[i].z, 
                                   120.0f, 0.0f, 0.0f, 0.0f, palTaboa, 2);
        } else if (sorted_objs[i].type == 2) { 
            SubmitObject(log_vertices, LOG_VERTICES_COUNT, log_faces, LOG_FACES_COUNT, 
                         sorted_objs[i].x, sorted_objs[i].y, sorted_objs[i].z, 
                         120.0f * (sorted_objs[i].variation == 0 ? 0.7f : 1.0f), 
                         sorted_objs[i].rot_x, sorted_objs[i].rot_y, sorted_objs[i].rot_z, palLog, 2);
            SetLastRenderDepthBias(0.0f);
        }
    }

    for (int i = 0; i < MAX_FLIES; i++) {
        if (flies[i].active) {
            float fly_y = flies[i].y + (sinf(angulo_global * 3.0f + i * 1.5f) * 0.2f);
            int (*active_pal)[3] = (flies[i].type == 1) ? palGoldenFly : palFly; // Define cor!
            
            SubmitObject(fly_vertices, FLY_VERTICES_COUNT, fly_faces, FLY_FACES_COUNT, 
                         flies[i].x, fly_y, flies[i].z, 120.0f, 0.0f, angulo_global * 2.0f + i, 0.0f, active_pal, 2);
        }
    }
}

void SubmitMainLilly() {
    static int palLillypad[2][3] = {{34,139,34}, {0,100,0}};
    SubmitObject(lillypad_vertices, LILLYPAD_VERTICES_COUNT, lillypad_faces, LILLYPAD_FACES_COUNT,
                 MAIN_LILLY_X_OFFSET, lilly_y, lilly_z, 120.0f*1.2f,
                 lilly_rot_x, 0.0f, lilly_rot_z, palLillypad, 2);
}

void SubmitSapo(float tongue_scale, float lilly_rx, float lilly_rz) {
    static int palSapo[5][3] = {{200,220,50}, {30,220,60}, {255, 0, 0}, {20,20,20}, {255,255,255}};
    int total_v = SAPO_CORPO_VERTICES_COUNT + SAPO_LINGUA_VERTICES_COUNT;
    int total_f = SAPO_CORPO_FACES_COUNT + SAPO_LINGUA_FACES_COUNT;
    int perna_v_counts[] = { SAPO_ESQ_FRENTE_COXA_VERTICES_COUNT, SAPO_ESQ_FRENTE_PERNA_VERTICES_COUNT, SAPO_DIR_FRENTE_COXA_VERTICES_COUNT, SAPO_DIR_FRENTE_PERNA_VERTICES_COUNT, SAPO_ESQ_TRAS_COXA_VERTICES_COUNT, SAPO_ESQ_TRAS_PERNA_VERTICES_COUNT, SAPO_DIR_TRAS_COXA_VERTICES_COUNT, SAPO_DIR_TRAS_PERNA_VERTICES_COUNT };
    int perna_f_counts[] = { SAPO_ESQ_FRENTE_COXA_FACES_COUNT, SAPO_ESQ_FRENTE_PERNA_FACES_COUNT, SAPO_DIR_FRENTE_COXA_FACES_COUNT, SAPO_DIR_FRENTE_PERNA_FACES_COUNT, SAPO_ESQ_TRAS_COXA_FACES_COUNT, SAPO_ESQ_TRAS_PERNA_FACES_COUNT, SAPO_DIR_TRAS_COXA_FACES_COUNT, SAPO_DIR_TRAS_PERNA_FACES_COUNT };
    for(int p = 0; p < 8; p++) { total_v += perna_v_counts[p]; total_f += perna_f_counts[p]; }
    
    static float combined_verts[2000][3];
    static Face3D combined_faces[2000];
    int current_v = 0;
    int current_f = 0;
    
    float rot_offset = -1.57f;
    float actual_rot = sapo_rot_y + rot_offset;
    float cos_r = cosf(actual_rot);
    float sin_r = sinf(actual_rot);

    float rx = (sapo_estado == 0) ? lilly_rx : 0.0f;
    float rz = (sapo_estado == 0) ? lilly_rz : 0.0f;
    float cos_rx = cosf(rx), sin_rx = sinf(rx);
    float cos_rz = cosf(rz), sin_rz = sinf(rz);

    for(int i = 0; i < SAPO_CORPO_VERTICES_COUNT; i++) {
        float x = sapo_corpo_vertices[i][0]; 
        float y = sapo_corpo_vertices[i][1]; 
        float z = sapo_corpo_vertices[i][2];
        
        float x1 = x * cos_r + z * sin_r;
        float y1 = y;
        float z1 = -x * sin_r + z * cos_r;
        
        float y2 = y1 * cos_rx - z1 * sin_rx;
        float z2 = y1 * sin_rx + z1 * cos_rx;
        float x2 = x1;
        
        combined_verts[current_v][0] = x2 * cos_rz - y2 * sin_rz;
        combined_verts[current_v][1] = x2 * sin_rz + y2 * cos_rz;
        combined_verts[current_v][2] = z2;
        current_v++;
    }

    const float* perna_verts[] = { (const float*)sapo_esq_frente_coxa_vertices, (const float*)sapo_esq_frente_perna_vertices, (const float*)sapo_dir_frente_coxa_vertices, (const float*)sapo_dir_frente_perna_vertices, (const float*)sapo_esq_tras_coxa_vertices, (const float*)sapo_esq_tras_perna_vertices, (const float*)sapo_dir_tras_coxa_vertices, (const float*)sapo_dir_tras_perna_vertices };
    const Face3D* perna_faces[] = { sapo_esq_frente_coxa_faces, sapo_esq_frente_perna_faces, sapo_dir_frente_coxa_faces, sapo_dir_frente_perna_faces, sapo_esq_tras_coxa_faces, sapo_esq_tras_perna_faces, sapo_dir_tras_coxa_faces, sapo_dir_tras_perna_faces };
    for(int p = 0; p < 8; p++) {
        const float (*src_v)[3] = (const float (*)[3])perna_verts[p];
        for(int i = 0; i < perna_v_counts[p]; i++) {
            float x = src_v[i][0]; 
            float y = src_v[i][1] + sapo_flexao * 0.1f; 
            float z = src_v[i][2];
            
            float x1 = x * cos_r + z * sin_r;
            float y1 = y;
            float z1 = -x * sin_r + z * cos_r;
            
            float y2 = y1 * cos_rx - z1 * sin_rx;
            float z2 = y1 * sin_rx + z1 * cos_rx;
            float x2 = x1;
            
            combined_verts[current_v][0] = x2 * cos_rz - y2 * sin_rz;
            combined_verts[current_v][1] = x2 * sin_rz + y2 * cos_rz;
            combined_verts[current_v][2] = z2;
            current_v++;
        }
    }

    for(int i = 0; i < SAPO_LINGUA_VERTICES_COUNT; i++) {
        float x = sapo_lingua_vertices[i][0]; 
        float y = sapo_lingua_vertices[i][1]; 
        float z = sapo_lingua_vertices[i][2];
        if (x > 0.45f) x *= tongue_scale; 
        
        float x1 = x * cos_r + z * sin_r;
        float y1 = y;
        float z1 = -x * sin_r + z * cos_r;
        
        float y2 = y1 * cos_rx - z1 * sin_rx;
        float z2 = y1 * sin_rx + z1 * cos_rx;
        float x2 = x1;
        
        combined_verts[current_v][0] = x2 * cos_rz - y2 * sin_rz;
        combined_verts[current_v][1] = x2 * sin_rz + y2 * cos_rz;
        combined_verts[current_v][2] = z2;
        current_v++;
    }

    int v_base = 0;
    for(int i = 0; i < SAPO_CORPO_FACES_COUNT; i++) { Face3D f = sapo_corpo_faces[i]; for(int j = 0; j < f.count; j++) f.v[j] += v_base; combined_faces[current_f++] = f; }
    v_base += SAPO_CORPO_VERTICES_COUNT;
    for(int p = 0; p < 8; p++) { for(int i = 0; i < perna_f_counts[p]; i++) { Face3D f = perna_faces[p][i]; for(int j = 0; j < f.count; j++) f.v[j] += v_base; combined_faces[current_f++] = f; } v_base += perna_v_counts[p]; }
    for(int i = 0; i < SAPO_LINGUA_FACES_COUNT; i++) { Face3D f = sapo_lingua_faces[i]; for(int j = 0; j < f.count; j++) f.v[j] += v_base; combined_faces[current_f++] = f; }

    SubmitObject(combined_verts, current_v, combined_faces, current_f, sapo_x + MAIN_LILLY_X_OFFSET, sapo_y, sapo_z, 120.0f, 0.0f, 0.0f, 0.0f, palSapo, 5);
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
        case WM_CLOSE: case WM_DESTROY: game_running = 0; PostQuitMessage(0); return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps; HDC hdc = BeginPaint(hwnd, &ps);
            RECT rect; GetClientRect(hwnd, &rect);
            int width = rect.right - rect.left; int height = rect.bottom - rect.top;
            HDC memDC = CreateCompatibleDC(hdc); HBITMAP memBitmap = CreateCompatibleBitmap(hdc, width, height);
            HBITMAP oldBitmap = (HBITMAP)SelectObject(memDC, memBitmap);
            
            DrawSunsetSky(memDC, width, height);
            SubmitMoon();
            RenderQueueFlush(memDC, width/2, height/2+50, cam_pitch, cam_yaw);
            
            SubmitCenario();
            SubmitAgua();
            DrawMoonReflection(memDC, width, height);

            SubmitMainLilly();
            SetLastRenderDepthBias(-0.2f);
            SubmitSapo(tongue_scale, lilly_rot_x, lilly_rot_z); 
            SetLastRenderDepthBias(-0.25f);
            RenderQueueFlush(memDC, width/2, height/2+50, cam_pitch, cam_yaw);

            int draw_x = 0;
            int draw_y = 0;
            if (screen_shake_frames > 0) {
                draw_x = (rand() % 11) - 5;
                draw_y = (rand() % 11) - 5;
                screen_shake_frames--;
            }

            BitBlt(hdc, draw_x, draw_y, width, height, memDC, 0, 0, SRCCOPY);
            SelectObject(memDC, oldBitmap); DeleteObject(memBitmap); DeleteDC(memDC);
            EndPaint(hwnd, &ps); return 0;
        }
        case WM_KEYDOWN: {
            // === COMANDOS DE PULO EM QUALQUER DIREÇÃO (W, A, S, D) ===
            if ((wParam == 'W' || wParam == 'A' || wParam == 'S' || wParam == 'D') && sapo_estado == 0) {
                float dx = 0.0f;
                float dz = 0.0f;

                // Lê múltiplas teclas permitindo pulos diagonais (ex: W + D)
                if (GetAsyncKeyState('W') & 0x8000) dz += 1.0f;
                if (GetAsyncKeyState('S') & 0x8000) dz -= 1.0f;
                if (GetAsyncKeyState('A') & 0x8000) dx -= 1.0f;
                if (GetAsyncKeyState('D') & 0x8000) dx += 1.0f;

                // Fallback caso a detecção simultânea falhe no primeiro frame
                if (dx == 0.0f && dz == 0.0f) {
                    if (wParam == 'W') dz = 1.0f;
                    if (wParam == 'S') dz = -1.0f;
                    if (wParam == 'A') dx = -1.0f;
                    if (wParam == 'D') dx = 1.0f;
                }

                // Se houver intenção de movimento
                if (dx != 0.0f || dz != 0.0f) {
                    // Calcula o ângulo perfeito na rosa dos ventos baseado em DX e DZ
                    target_rot_y = atan2f(dx, dz);
                    
                    // Impede giros inteiros (360º), forçando o sapo a virar pelo caminho mais curto
                    while (sapo_rot_y > target_rot_y + 3.14159f) sapo_rot_y -= 6.28318f;
                    while (sapo_rot_y < target_rot_y - 3.14159f) sapo_rot_y += 6.28318f;

                    // Ajusta a câmera de forma cinemática dependendo se fomos pra esquerda/direita/centro
                    if (dx > 0.5f) target_cam_yaw = 0.4f;
                    else if (dx < -0.5f) target_cam_yaw = -0.4f;
                    else target_cam_yaw = 0.0f;

                    sapo_estado = 1; // Inicia a animação de virar para pular
                }
            }

            // === TECLA J: Mira corrigida e dispara na mosca MAIS PRÓXIMA ===
            if (wParam == 'J' && tongue_state == 0) {
                int closest_fly = -1;
                float min_dist = 999.0f;
                float current_sapo_x = sapo_x + MAIN_LILLY_X_OFFSET;

                for (int i = 0; i < MAX_FLIES; i++) {
                    if (flies[i].active) {
                        float dx = flies[i].x - current_sapo_x;
                        float dz = flies[i].z - sapo_z;
                        float dist = sqrtf(dx*dx + dz*dz);
                        if (dist < min_dist) {
                            min_dist = dist;
                            closest_fly = i;
                        }
                    }
                }

                if (closest_fly != -1) {
                    float dx = flies[closest_fly].x - current_sapo_x;
                    float dz = flies[closest_fly].z - sapo_z;
                    
                    // Ajuste de rotação: vira o sapo instantaneamente para o alvo
                    sapo_rot_y = atan2f(dx, dz);
                    target_rot_y = sapo_rot_y;
                    tongue_state = 1; 
                }
            }

            // === TECLA L: Mira corrigida e dispara no tronco MAIS PRÓXIMO ===
            if (wParam == 'L' && tongue_state == 0) {
                int closest_log = -1;
                float min_dist = 999.0f;
                float current_sapo_x = sapo_x + MAIN_LILLY_X_OFFSET;
                int total_env = MAX_LOTUS + MAX_TABOAS + MAX_LOGS;

                for (int i = MAX_LOTUS + MAX_TABOAS; i < total_env; i++) {
                    float dx = scene_objects[i].x - current_sapo_x;
                    float dz = scene_objects[i].z - sapo_z;
                    float dist = sqrtf(dx*dx + dz*dz);
                    if (dist < min_dist) {
                        min_dist = dist;
                        closest_log = i;
                    }
                }

                if (closest_log != -1) {
                    float dx = scene_objects[closest_log].x - current_sapo_x;
                    float dz = scene_objects[closest_log].z - sapo_z;
                    
                    // Mesma correção de mira para troncos
                    sapo_rot_y = atan2f(dx, dz);
                    target_rot_y = sapo_rot_y;
                    tongue_state = 1; 
                }
            }

            if (wParam == VK_ESCAPE) { game_running = 0; PostMessage(hwnd, WM_CLOSE, 0, 0); }
            break;
        }
    }
    return DefWindowProc(hwnd, uMsg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    InitGame(); 
    const char CLASS_NAME[] = "SapoGameClass"; 
    WNDCLASS wc = {0};
    wc.lpfnWndProc = WindowProc; 
    wc.hInstance = hInstance; 
    wc.lpszClassName = CLASS_NAME; 
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    
    if (!RegisterClass(&wc)) return 0;
    
    HWND hwnd = CreateWindowEx(
        0, CLASS_NAME, "Lilly & Flip 3D - Arcade Edition",
        WS_OVERLAPPEDWINDOW | WS_MAXIMIZE, CW_USEDEFAULT, CW_USEDEFAULT,
        CW_USEDEFAULT, CW_USEDEFAULT, NULL, NULL, hInstance, NULL
    );
    
    if (hwnd == NULL) return 0;
    
    ShowWindow(hwnd, nCmdShow);
    MSG msg; 
    LARGE_INTEGER freq, lastTime, currentTime; 
    QueryPerformanceFrequency(&freq); 
    QueryPerformanceCounter(&lastTime);
    
    while (game_running) {
        while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) { 
            TranslateMessage(&msg); 
            DispatchMessage(&msg); 
        }
        QueryPerformanceCounter(&currentTime);
        float deltaTime = (float)(currentTime.QuadPart - lastTime.QuadPart) / freq.QuadPart;
        if (deltaTime > 0.1f) deltaTime = 0.016f; 
        lastTime = currentTime;
        
        UpdateGame(deltaTime); 
        InvalidateRect(hwnd, NULL, FALSE); 
        Sleep(16);
    }
    return 0;
}