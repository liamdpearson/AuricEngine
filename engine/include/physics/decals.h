#include "include/scene/object.h"


struct Decal
{
    glm::mat4 world;
    glm::mat4 invWorld;
    unsigned int texture;
};

namespace Auric::Physics
{

extern const char* decalVertShader;
extern const char* decalFragShader;

extern std::vector<float> cubeVerts;

}


