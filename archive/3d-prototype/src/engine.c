#include "engine.h"

RenderObject renderQueue[MAX_RENDER_OBJECTS];
int renderQueueCount = 0;

void SubmitObject(const float (*vertices)[3], int vCount, const Face3D *faces, int fCount,
                  float posX, float posY, float posZ, float scale,
                  float rotX, float rotY, float rotZ,
                  int (*palette)[3], int paletteSize) {
    if (renderQueueCount < MAX_RENDER_OBJECTS) {
        RenderObject *obj = &renderQueue[renderQueueCount++];
        obj->vertices = vertices;
        obj->vCount = vCount;
        obj->faces = faces;
        obj->fCount = fCount;
        obj->posX = posX;
        obj->posY = posY;
        obj->posZ = posZ;
        obj->rotX = rotX;
        obj->rotY = rotY;
        obj->rotZ = rotZ;
        obj->scale = scale;
        obj->depthBias = 0.0f;
        obj->palette = palette;
        obj->paletteSize = paletteSize;
    }
}

void SetLastRenderDepthBias(float depthBias) {
    if (renderQueueCount > 0) {
        renderQueue[renderQueueCount - 1].depthBias = depthBias;
    }
}

void SubmitDeformableObject(float (*vertices)[3], int vCount, const Face3D *faces, int fCount,
                            float posX, float posY, float posZ, float scale,
                            float rotX, float rotY, float rotZ,
                            int (*palette)[3], int paletteSize) {
    // A implementação é a mesma, mas aceita vértices não-const (modificáveis)
    SubmitObject((const float (*)[3])vertices, vCount, faces, fCount,
                 posX, posY, posZ, scale,
                 rotX, rotY, rotZ,
                 palette, paletteSize);
}

typedef struct {
    int objectIndex;
    int faceIndex;
    float zDepth;
} RenderFaceGlobal;

int CompareFacesGlobal(const void* a, const void* b) {
    const RenderFaceGlobal* f1 = (const RenderFaceGlobal*)a;
    const RenderFaceGlobal* f2 = (const RenderFaceGlobal*)b;

    // Se a diferença de profundidade for significativa, ordena pela profundidade
    if (fabsf(f1->zDepth - f2->zDepth) > 0.0001f) {
        return (f1->zDepth < f2->zDepth) ? 1 : -1;
    }

    // Ordenação secundária para garantir estabilidade:
    // Objetos com índices menores vêm primeiro, depois pela face.
    if (f1->objectIndex != f2->objectIndex) return f1->objectIndex - f2->objectIndex;
    return f1->faceIndex - f2->faceIndex;
}

void RenderQueueFlush(HDC hdc, int offsetX, int offsetY, float cam_pitch, float cam_yaw) {
    int totalFaces = 0;
    for (int i = 0; i < renderQueueCount; i++) {
        totalFaces += renderQueue[i].fCount;
    }

    RenderFaceGlobal *allFaces = (RenderFaceGlobal*)malloc(totalFaces * sizeof(RenderFaceGlobal));
    int faceCounter = 0;

    float cp = cosf(cam_pitch), sp = sinf(cam_pitch);
    float cy_cam = cosf(cam_yaw), sy_cam = sinf(cam_yaw);

    for (int i = 0; i < renderQueueCount; i++) {
        RenderObject *obj = &renderQueue[i];
        
        float cx = cosf(obj->rotX), sx = sinf(obj->rotX);
        float cy = cosf(obj->rotY), sy = sinf(obj->rotY);
        float cz = cosf(obj->rotZ), sz = sinf(obj->rotZ);

        float transformed_verts[obj->vCount][3];

        for (int v = 0; v < obj->vCount; v++) {
            float x = obj->vertices[v][0];
            float y = obj->vertices[v][1];
            float z = obj->vertices[v][2];
            
            float y1 = y * cx - z * sx;
            float z1 = y * sx + z * cx;
            float x1 = x;
            
            float x2 = x1 * cy + z1 * sy;
            float y2 = y1;
            float z2 = -x1 * sy + z1 * cy;
            
            float x3 = x2 * cz - y2 * sz;
            float y3 = x2 * sz + y2 * cz;
            float z3 = z2;
            
            float wx = x3 + obj->posX;
            float wy = y3 + obj->posY;
            float wz = z3 + obj->posZ;
            
            float x_yaw = wx * cy_cam + wz * sy_cam;
            float y_yaw = wy;
            float z_yaw = -wx * sy_cam + wz * cy_cam;

            transformed_verts[v][0] = x_yaw;
            transformed_verts[v][1] = y_yaw * cp - z_yaw * sp;
            transformed_verts[v][2] = y_yaw * sp + z_yaw * cp;
        }

        for (int f = 0; f < obj->fCount; f++) {
            allFaces[faceCounter].objectIndex = i;
            allFaces[faceCounter].faceIndex = f;
            float zMax = -1000000.0f;
            int vC = obj->faces[f].count;
            for (int v = 0; v < vC; v++) {
                float z = transformed_verts[obj->faces[f].v[v]][2];
                if (z > zMax) zMax = z;
            }
            allFaces[faceCounter].zDepth = zMax + obj->depthBias;
            faceCounter++;
        }
    }

    qsort(allFaces, totalFaces, sizeof(RenderFaceGlobal), CompareFacesGlobal);

    /* Luar alto vindo da direita: mantém a cena legível, porém fria e noturna. */
    float lightX = -0.45f, lightY = 0.80f, lightZ = -0.70f;

    for (int i = 0; i < totalFaces; i++) {
        RenderObject *obj = &renderQueue[allFaces[i].objectIndex];
        Face3D f = obj->faces[allFaces[i].faceIndex];
        
        float cx = cosf(obj->rotX), sx = sinf(obj->rotX);
        float cy = cosf(obj->rotY), sy = sinf(obj->rotY);
        float cz = cosf(obj->rotZ), sz = sinf(obj->rotZ);

        POINT poly[10];
        float transformed_v[f.count][3];
        for (int v = 0; v < f.count; v++) {
            float x = obj->vertices[f.v[v]][0];
            float y = obj->vertices[f.v[v]][1];
            float z = obj->vertices[f.v[v]][2];
            
            float y1 = y * cx - z * sx;
            float z1 = y * sx + z * cx;
            float x1 = x;
            
            float x2 = x1 * cy + z1 * sy;
            float y2 = y1;
            float z2 = -x1 * sy + z1 * cy;
            
            float x3 = x2 * cz - y2 * sz;
            float y3 = x2 * sz + y2 * cz;
            float z3 = z2;
            
            float wx = x3 + obj->posX;
            float wy = y3 + obj->posY;
            float wz = z3 + obj->posZ;
            
            float x_yaw = wx * cy_cam + wz * sy_cam;
            float y_yaw = wy;
            float z_yaw = -wx * sy_cam + wz * cy_cam;

            float tx = x_yaw;
            float ty = y_yaw * cp - z_yaw * sp;
            
            poly[v].x = (int)(tx * obj->scale) + offsetX;
            poly[v].y = (int)(-ty * obj->scale) + offsetY;
            
            transformed_v[v][0] = x_yaw;
            transformed_v[v][1] = y_yaw * cp - z_yaw * sp;
            transformed_v[v][2] = y_yaw * sp + z_yaw * cp;
        }
        
        float vec1[3] = { transformed_v[1][0] - transformed_v[0][0], transformed_v[1][1] - transformed_v[0][1], transformed_v[1][2] - transformed_v[0][2] };
        float vec2[3] = { transformed_v[2][0] - transformed_v[0][0], transformed_v[2][1] - transformed_v[0][1], transformed_v[2][2] - transformed_v[0][2] };
        
        float normX = (vec1[1] * vec2[2]) - (vec1[2] * vec2[1]);
        float normY = (vec1[2] * vec2[0]) - (vec1[0] * vec2[2]);
        float normZ = (vec1[0] * vec2[1]) - (vec1[1] * vec2[0]);
        float length = sqrtf(normX*normX + normY*normY + normZ*normZ);
        if (length != 0) { normX /= length; normY /= length; normZ /= length; }
        
        float dot = fabsf((normX * lightX) + (normY * lightY) + (normZ * lightZ));
        if (dot < 0.42f) dot = 0.42f;
        if (dot > 1.0f) dot = 1.0f;
        
        int mat_id = f.mat_id;
        if (mat_id >= obj->paletteSize) mat_id = 0;
        
        HBRUSH faceBrush = CreateSolidBrush(RGB((int)(obj->palette[mat_id][0] * dot), (int)(obj->palette[mat_id][1] * dot), (int)(obj->palette[mat_id][2] * dot)));
        HPEN edgePen = CreatePen(PS_SOLID, 1, RGB((int)(obj->palette[mat_id][0] * dot), (int)(obj->palette[mat_id][1] * dot), (int)(obj->palette[mat_id][2] * dot))); 
        
        SelectObject(hdc, faceBrush);
        SelectObject(hdc, edgePen);
        Polygon(hdc, poly, f.count);
        
        DeleteObject(faceBrush);
        DeleteObject(edgePen);
    }
    
    free(allFaces);
    renderQueueCount = 0;
}
