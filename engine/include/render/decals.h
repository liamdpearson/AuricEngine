#include "include/physics/raycast.h"
#include "include/scene/object.h"

#include <vector>


struct Decal
{
    glm::mat4 world;
    glm::mat4 invWorld;
    unsigned int texture;
};

namespace Auric::Render
{

extern unsigned int decalProgram;

extern int decalModelLoc, decalProjLoc, decalViewLoc;
extern int screenLightingLoc, screenDepthLoc, decalTexLoc, invDecalModelLoc, invViewProjLoc;

extern const char* decalVertShader;
extern const char* decalFragShader;

extern std::vector<float> cubeVerts;

extern std::vector<unsigned int> cubeIdx;

extern unsigned int decalVAO, decalVBO, decalEBO;

extern std::vector<Decal> decals;

void createDecal(RaycastHit rayHit, unsigned int texture, float scaleX,
                 float scaleY, float depth, bool randomOrientation);

void initDecalRenderVars();

void drawDecals();

void buildDecalProgram();

}


