#ifndef ENGINE_H
#define ENGINE_H

#include <windows.h>
#include <math.h>
#include <stdlib.h>
#include "models_common.h"

// Estrutura para representar qualquer objeto renderizável
typedef struct {
    const float (*vertices)[3];
    int vCount;
    const Face3D *faces;
    int fCount;
    float posX, posY, posZ;
    float rotX, rotY, rotZ;
    float scale;
    float depthBias;
    int (*palette)[3];
    int paletteSize;
} RenderObject;

#define MAX_RENDER_OBJECTS 100
extern RenderObject renderQueue[MAX_RENDER_OBJECTS];
extern int renderQueueCount;

void SubmitObject(const float (*vertices)[3], int vCount, const Face3D *faces, int fCount,
                  float posX, float posY, float posZ, float scale,
                  float rotX, float rotY, float rotZ,
                  int (*palette)[3], int paletteSize);

void SetLastRenderDepthBias(float depthBias);

// Nova função para objetos com vértices deformáveis (já transformados)
void SubmitDeformableObject(float (*vertices)[3], int vCount, const Face3D *faces, int fCount,
                            float posX, float posY, float posZ, float scale,
                            float rotX, float rotY, float rotZ,
                            int (*palette)[3], int paletteSize);

void RenderQueueFlush(HDC hdc, int offsetX, int offsetY, float cam_pitch, float cam_yaw);

#endif // ENGINE_H
