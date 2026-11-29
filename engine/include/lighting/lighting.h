#pragma once

#include <glm/glm.hpp>

#include <vector>
#include <utility>
#include <string>

#include "include/physics/types.h"
#include "include/physics/raycast.h"


// scene light used only in lighting bake
struct Light
{
    std::string name;
    std::string tag;
    glm::vec3 color;
    float intensity;
    float radius;
    float falloff;

    virtual ~Light() = default;
};

struct PointLight : Light
{
    glm::vec3 pos;
};

struct LineLight : Light 
{
    glm::vec3 start;
    glm::vec3 end;
    int segments;
};

struct RectLight: Light
{
    glm::vec3 p0, p1;
    float angle, distance;
    int longSideSegs;
};

struct LightGridNode
{
    glm::vec3 color, dir;
    bool valid;
};

struct LightGrid
{
    std::vector<LightGridNode> values;
    glm::vec3 min{INFINITY}, max{-INFINITY};
};

namespace Auric::Lighting
{

extern std::vector<Light*> lights;
extern float ambient;
extern std::vector<Tri> occluders;
extern BVHnode rootNode;
extern LightGrid lightGrid;

glm::vec3 sampleLightAt(const glm::vec3& p);

std::pair<glm::vec3, glm::vec3> gridLightAt(const glm::vec3& p);

void bakeSceneLighting();

}
