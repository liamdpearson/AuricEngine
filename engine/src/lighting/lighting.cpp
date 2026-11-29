#include "include/lighting/lighting.h"
#include "include/physics/raycast.h"

#include <glm/ext/vector_float3.hpp>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>         // value_ptr (hand a matrix to OpenGL)
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/rotate_vector.hpp>
#include <xatlas/xatlas.h>

#include <vector>
#include <iostream>
#include <algorithm>
#include <utility>
#include <queue>

#include "include/lighting/lightmap.h"
#include "include/scene/object.h"


using namespace Auric;

namespace Auric::Lighting
{

std::vector<Light*> lights;
float ambient = 1.0f; // default value overriden in loadScene
std::vector<Tri> occluders;
BVHnode rootNode;
LightGrid lightGrid;

glm::vec3 sampleLightAt(const glm::vec3& p)
{
    glm::vec3 lit(ambient);

    for (const Light* l: lights)
    {
        // point lights
        if (const PointLight* light = dynamic_cast<const PointLight*>(l)) {
            glm::vec3 toLight = light->pos - p;
            float dist = glm::length(toLight);
            if (dist < 0.00001f || dist > light->radius) continue;
            glm::vec3 dir = glm::normalize(toLight);

            if (Physics::rayOccluded(p, dir, dist, rootNode)) continue;
            
            float a = 1/(1+(dist/light->falloff)*(dist/light->falloff));
            float b = 1/(1+(light->radius/light->falloff)*(light->radius/light->falloff));
            float denom = 1 - b;

            float atten = light->intensity * (a - b) / denom;
            atten = std::max(atten, 0.0f); // this line kinda useless(line 34) but better safe than sorry
            lit += light->color * atten;
        }
        else if (const LineLight* light = dynamic_cast<const LineLight*>(l)) {
            const glm::vec3 startToEnd= light->end - light->start;

            for (int i = 0; i <= light->segments; i++) {
                
                const glm::vec3 pos = light->start + ((float)i/(float)light->segments) * startToEnd;
                glm::vec3 toLight = pos - p;
                float dist = glm::length(toLight);
                if (dist > light->radius) continue;
                glm::vec3 dir = glm::normalize(toLight);

                if (Physics::rayOccluded(p, dir, dist, rootNode)) continue;
                
                float a = 1/(1+(dist/light->falloff)*(dist/light->falloff));
                float b = 1/(1+(light->radius/light->falloff)*(light->radius/light->falloff));
                float denom = 1 - b;

                float atten = light->intensity/(float)(light->segments+1) * (a - b) / denom;
                atten = std::max(atten, 0.0f); // this line kinda useless(line 34) but better safe than sorry
                lit += light->color * atten;
            }
        }
        else if (const RectLight* light = dynamic_cast<const RectLight*>(l)) {
            const glm::vec3 p0 = light->p0, p1 = light->p1;
            const glm::vec3 p0p1 = p1 - p0;
            const glm::vec3 n = glm::normalize(p0p1);
            glm::vec3 ref = std::abs(n.x) > 0.99f ? glm::vec3{0,1,0} : glm::vec3{1,0,0};
            
            ref = glm::normalize(ref - glm::dot(ref, n) * n);
            const glm::vec3 dir = glm::rotate(ref, light->angle, glm::normalize(p0p1)) * light->distance;

            float d1 = glm::length(p0p1);
            float d2 = light->distance;

            const glm::vec3 p2 = p0 + dir;
            const glm::vec3 p0p2 = p2 - p0;

            int aSegs; // the segments from p0 to p1
            int bSegs; // the segments from p0 to p2

            if (d1 > d2) {
                aSegs = light->longSideSegs;
                bSegs = (int)(light->longSideSegs * d2/d1);
            } else {
                bSegs = light->longSideSegs;
                aSegs = (int)(light->longSideSegs * d1/d2);
            }

            aSegs = aSegs < 1 ? 1 : aSegs;
            bSegs = bSegs < 1 ? 1 : bSegs;

            for (int i = 0; i <= aSegs; ++i) {
                glm::vec3 aOff = p0p1/(float)aSegs * (float)i;

                for (int j = 0; j <= bSegs; ++j) {
                    glm::vec3 bOff = p0p2/(float)bSegs * (float)j;
                    const glm::vec3 pos = p0 + aOff + bOff;

                    glm::vec3 toLight = pos - p;
                    float dist = glm::length(toLight);
                    if (dist > light->radius) continue;
                    glm::vec3 dir = glm::normalize(toLight);

                    if (Physics::rayOccluded(p, dir, dist, rootNode)) continue;
                    
                    float a = 1/(1+(dist/light->falloff)*(dist/light->falloff));
                    float b = 1/(1+(light->radius/light->falloff)*(light->radius/light->falloff));
                    float denom = 1 - b;

                    float atten = light->intensity/(float)((aSegs+1) * (bSegs+1)) * (a - b) / denom;
                    atten = std::max(atten, 0.0f); // this line kinda useless(line 34) but better safe than sorry
                    lit += light->color * atten;
                }
            }
        }
    }
    // if r, g, or b is over 1.0f then divide them all by the largest one. this
    // will force the values between 0 and 1 while still preserving the hue
    float peak = glm::max(lit.r, glm::max(lit.g, lit.b));
    if (peak > 1.0f) lit /= peak;

    return lit;
}

std::pair<glm::vec3, glm::vec3> sampleLightAndDir(const glm::vec3& p)
{
    glm::vec3 lit(ambient);
    glm::vec3 dir(0.0f);

    for (const Light* l: lights)
    {
        if (const PointLight* light = dynamic_cast<const PointLight*>(l)) {
            glm::vec3 toLight = light->pos - p;
            float dist = glm::length(toLight);
            if (dist < 0.00001f || dist > light->radius) continue;
            glm::vec3 d = glm::normalize(toLight);

            if (Physics::rayOccluded(p, d, dist, rootNode)) continue;
            
            float a = 1/(1+(dist/light->falloff)*(dist/light->falloff));
            float b = 1/(1+(light->radius/light->falloff)*(light->radius/light->falloff));
            float denom = 1 - b;

            float atten = light->intensity * (a - b) / denom;
            atten = std::max(atten, 0.0f); // this line kinda useless but better safe than sorry
            lit += light->color * atten;

            dir += d * atten;
        }
        else if (const LineLight* light = dynamic_cast<const LineLight*>(l)) {
            const glm::vec3 startToEnd= light->end - light->start;

            for (int i = 0; i <= light->segments; i++) {
                const glm::vec3 pos = light->start + ((float)i/(float)light->segments) * startToEnd;
                glm::vec3 toLight = pos - p;
                float dist = glm::length(toLight);
                if (dist < 0.00001f || dist > light->radius) continue;
                glm::vec3 d = glm::normalize(toLight);

                if (Physics::rayOccluded(p, d, dist, rootNode)) continue;
                
                float a = 1/(1+(dist/light->falloff)*(dist/light->falloff));
                float b = 1/(1+(light->radius/light->falloff)*(light->radius/light->falloff));
                float denom = 1 - b;

                float atten = light->intensity/(float)(light->segments+1) * (a - b) / denom;
                atten = std::max(atten, 0.0f); // this line kinda useless but better safe than sorry
                lit += light->color * atten;

                dir += d * atten;
            }
        }
        else if (const RectLight* light = dynamic_cast<const RectLight*>(l)) {
            const glm::vec3 p0 = light->p0, p1 = light->p1;
            const glm::vec3 p0p1 = p1 - p0;
            const glm::vec3 n = glm::normalize(p0p1);
            glm::vec3 ref = std::abs(n.x) > 0.99f ? glm::vec3{0,1,0} : glm::vec3{1,0,0};
            
            ref = glm::normalize(ref - glm::dot(ref, n) * n);
            const glm::vec3 dd = glm::rotate(ref, light->angle, glm::normalize(p0p1)) * light->distance;

            float d1 = glm::length(p0p1);
            if (d1 < 1e-6f) continue;
            float d2 = light->distance;

            const glm::vec3 p2 = p0 + dd;
            const glm::vec3 p0p2 = p2 - p0;

            int aSegs; // the segments from p0 to p1
            int bSegs; // the segments from p0 to p2

            if (d1 > d2) {
                aSegs = light->longSideSegs;
                bSegs = (int)(light->longSideSegs * d2/d1);
            } else {
                bSegs = light->longSideSegs;
                aSegs = (int)(light->longSideSegs * d1/d2);
            }

            aSegs = aSegs < 1 ? 1 : aSegs;
            bSegs = bSegs < 1 ? 1 : bSegs;

            for (int i = 0; i <= aSegs; ++i) {
                glm::vec3 aOff = p0p1/(float)aSegs * (float)i;

                for (int j = 0; j <= bSegs; ++j) {
                    glm::vec3 bOff = p0p2/(float)bSegs * (float)j;
                    const glm::vec3 pos = p0 + aOff + bOff;

                    glm::vec3 toLight = pos - p;
                    float dist = glm::length(toLight);
                    if (dist < 0.00001f || dist > light->radius) continue;
                    glm::vec3 d = glm::normalize(toLight);

                    if (Physics::rayOccluded(p, d, dist, rootNode)) continue;
                    
                    float a = 1/(1+(dist/light->falloff)*(dist/light->falloff));
                    float b = 1/(1+(light->radius/light->falloff)*(light->radius/light->falloff));
                    float denom = 1 - b;

                    float atten = light->intensity/(float)((aSegs+1) * (bSegs+1)) * (a - b) / denom;
                    atten = std::max(atten, 0.0f); // this line kinda useless but better safe than sorry
                    lit += light->color * atten;

                    dir += d * atten;
                }
            }
        }
    }
    // if r, g, or b is over 1.0f then divide them all by the largest one. this
    // will force the values between 0 and 1 while still preserving the hue
    float peak = glm::max(lit.r, glm::max(lit.g, lit.b));
    if (peak > 1.0f) lit /= peak;

    // grid points that no light reached have nothing to normalise, and
    // normalising a zero vector would hand back NaNs.
    if (glm::dot(dir, dir) > 0.0f) dir = glm::normalize(dir);
    std::pair<glm::vec3, glm::vec3> pair{lit, dir};

    return pair;
}

// CLAUDE GENERATED FUNCTION
static int pointToIndex(int x, int y, int z, int ny, int nz)
{
    return (x * ny + y) * nz + z;
}

// CLAUDE GENERATED FUNCTION
static glm::vec3 indexToPoint(int i, int ny, int nz)
{
    return glm::vec3(i / (ny * nz), (i / nz) % ny, i % nz);
}

// CLAUDE GENERATED FUNCTION
// takes in a point in space and returns the trilinearly interpolated
// color and dominant light direction of that point based on the 8 known
// values in the light grid that make up the cube around the point.
std::pair<glm::vec3, glm::vec3> gridLightAt(const glm::vec3& p)
{
    const std::vector<LightGridNode>& values = lightGrid.values;
    const glm::vec3& min = lightGrid.min; const glm::vec3& max = lightGrid.max;

    if (values.empty())
        return std::pair<glm::vec3, glm::vec3>{glm::vec3{ambient}, glm::vec3{0.0f}};

    // the grid holds one sample per unit, from min to max inclusive.
    int nx = (int)max.x - (int)min.x + 1;
    int ny = (int)max.y - (int)min.y + 1;
    int nz = (int)max.z - (int)min.z + 1;

    // nothing baked yet (or a grid that doesn't match the bounds box), so
    // fall back to flat ambient with no direction.
    if (nx < 1 || ny < 1 || nz < 1 || values.size() != (size_t)nx * ny * nz)
        return std::pair<glm::vec3, glm::vec3>{glm::vec3(ambient), glm::vec3(0.0f)};

    // position relative to the corner of the bounds box, clamped inside it
    // so points outside the scene just use the nearest samples.
    float fx = glm::clamp(p.x - min.x, 0.0f, (float)(nx - 1));
    float fy = glm::clamp(p.y - min.y, 0.0f, (float)(ny - 1));
    float fz = glm::clamp(p.z - min.z, 0.0f, (float)(nz - 1));

    // low corner of the cube around p. held one short of the last sample so
    // the high corner is always in range, and both collapse if an axis only
    // has a single sample.
    int x0 = std::min((int)fx, std::max(nx - 2, 0));
    int y0 = std::min((int)fy, std::max(ny - 2, 0));
    int z0 = std::min((int)fz, std::max(nz - 2, 0));
    int x1 = std::min(x0 + 1, nx - 1);
    int y1 = std::min(y0 + 1, ny - 1);
    int z1 = std::min(z0 + 1, nz - 1);

    // how far p sits between the two corners on each axis.
    float tx = fx - (float)x0;
    float ty = fy - (float)y0;
    float tz = fz - (float)z0;

    int i000 = pointToIndex(x0, y0, z0, ny, nz);
    int i100 = pointToIndex(x1, y0, z0, ny, nz);
    int i010 = pointToIndex(x0, y1, z0, ny, nz);
    int i110 = pointToIndex(x1, y1, z0, ny, nz);
    int i001 = pointToIndex(x0, y0, z1, ny, nz);
    int i101 = pointToIndex(x1, y0, z1, ny, nz);
    int i011 = pointToIndex(x0, y1, z1, ny, nz);
    int i111 = pointToIndex(x1, y1, z1, ny, nz);

    glm::vec3 lit{0.0f}, dir{0.0f};

    float total = 0.0f;

    int indices[8] = {
        i000, i100, i010, i110,
        i001, i101, i011, i111
    };
    float weights[8] = {
        (1-tx)*(1-ty)*(1-tz), tx*(1-ty)*(1-tz), (1-tx)*ty*(1-tz), tx*ty*(1-tz),
        (1-tx)*(1-ty)*tz, tx*(1-ty)*tz, (1-tx)*ty*tz, tx*ty*tz
    };

    for (int i = 0; i < 8; ++i) {
        LightGridNode node = lightGrid.values[indices[i]];
        if (!node.valid) continue;
        lit += node.color * weights[i];
        dir += node.dir * weights[i];
        total += weights[i];
    }

    if (total < 0.0001f)
        return std::pair<glm::vec3, glm::vec3>{glm::vec3{ambient}, glm::vec3{0.0f}};

    lit /= total;
    // averaging unit vectors doesn't give a unit vector, and corners that
    // cancel out or were never lit leave nothing to normalise.
    if (glm::dot(dir, dir) > 0.0f) dir = glm::normalize(dir);

    // std::cout << dir.x << ' ' << dir.y << ' ' << dir.z << '\n';
    return std::pair<glm::vec3, glm::vec3>{lit, dir};
}

static void collectMeshOccluders(MeshComponent* mesh, std::vector<Tri>& out)
{
    Object* owner = mesh->owner;
    if (!mesh) return;

    const glm::mat4& w = owner->getWorld();
    const std::vector<unsigned int>& indices = mesh->indices;
    const std::vector<float>& vertices = mesh->vertices;

    for (size_t i = 0; i + 2 < indices.size(); i += 3)
    {
        glm::vec3 corner[3];
        for (int c = 0; c < 3; ++c)
        {
            size_t v = (size_t)indices[i + c] * Constants::VERTEX_FLOATS;
            glm::vec3 local(vertices[v], vertices[v + 1], vertices[v + 2]);
            corner[c] = glm::vec3(w * glm::vec4(local, 1.0f));
        }
        Tri t{corner[0], corner[1], corner[2]};
        out.push_back(t);
    }
}

// original bake lighting call
void bakeSceneLighting()
{
    occluders.clear();
    lightGrid = LightGrid{};

    // collect light occluder triangles
    forEachObj([](Object& obj) {
        MeshComponent* mesh = obj.getComponent<MeshComponent>();
        if (!mesh) return;
        LightMapComponent* lm = obj.getComponent<LightMapComponent>();
        if (!lm) return;

        collectMeshOccluders(mesh, occluders);
    });
    
    std::cout << "baked " << occluders.size() << " occluder Tris"  << '\n';

    if (occluders.size() == 0) return;

    // set light grid dimentions
    glm::vec3& min = lightGrid.min;
    glm::vec3& max = lightGrid.max;

    for (const Tri& tri : occluders)
    {
        std::vector<glm::vec3> verts{tri.a, tri.b, tri.c};
        for (const glm::vec3& v : verts)
        {
            min.x = std::min(min.x, v.x); max.x = std::max(max.x, v.x);
            min.y = std::min(min.y, v.y); max.y = std::max(max.y, v.y);
            min.z = std::min(min.z, v.z); max.z = std::max(max.z, v.z);
        }
    }

    min.x = floor(min.x) - 1; min.y = floor(min.y) - 1; min.z = floor(min.z) - 1;
    max.x = floor(max.x) + 2; max.y = floor(max.y) + 2; max.z = floor(max.z) + 2;

    int nx = max.x - min.x + 1;
    int ny = max.y - min.y + 1;
    int nz = max.z - min.z + 1;

    // create the BVH nodes for fast raycasting
    std::vector<Tri*> occluderRefs;
    for (Tri& t : occluders)
        occluderRefs.push_back(&t);

    rootNode = BVHnode{
        AABB{lightGrid.min, lightGrid.max},
        nullptr, nullptr,
        occluderRefs,
        false
    };
    Physics::splitBVHnode(&rootNode);

    std::cout << "Light Grid Dimensions(-X X -Y Y -Z Z): ";
    std::cout << min.x << ' ' << max.x << ' ' << min.y << ' ' 
              << max.y << ' ' << min.z << ' ' << max.z << '\n';

    
    // build light grid
    for (int x = min.x; x <= max.x; ++x)
    {
        for (int y = min.y; y <= max.y; ++y)
        {
            for (int z = min.z; z <= max.z; ++z)
            {
                std::pair<glm::vec3, glm::vec3> litAndDir = sampleLightAndDir(glm::vec3(x, y, z));
                lightGrid.values.push_back(LightGridNode{litAndDir.first, litAndDir.second, false});
            }
        }
    }
    
    std::queue<int> queue;

    // collects all nodes in the lightGrid that have
    // been hit by a light and pushes them to the queue
    for (int i = 0; i < (int)lightGrid.values.size(); ++i)
    {
        LightGridNode& node = lightGrid.values[i];
        if (node.color != glm::vec3{ambient}) {
            node.valid = true;
            queue.push(i);
        }
    }

    while (!queue.empty()) {
        int i = queue.front();
        glm::vec3 cur = indexToPoint(i, ny, nz);
        queue.pop();

        int x = int(cur.x); int y = int(cur.y); int z = int(cur.z);

        // all potential neighbors that havent been seen before
        std::vector<glm::vec3> neighbors;

        if (x > 0      && !lightGrid.values[i - ny * nz].valid) neighbors.push_back(glm::vec3(x-1, y, z));
        if (x < nx - 1 && !lightGrid.values[i + ny * nz].valid) neighbors.push_back(glm::vec3(x+1, y, z));
        if (y > 0      && !lightGrid.values[i - nz].valid) neighbors.push_back(glm::vec3(x, y-1, z));
        if (y < ny - 1 && !lightGrid.values[i + nz].valid) neighbors.push_back(glm::vec3(x, y+1, z));
        if (z > 0      && !lightGrid.values[i - 1].valid) neighbors.push_back(glm::vec3(x, y, z-1));
        if (z < nz - 1 && !lightGrid.values[i + 1].valid) neighbors.push_back(glm::vec3(x, y, z+1));

        for (const glm::vec3& neighbor : neighbors) {
            glm::vec3 pad = (neighbor - cur) * 0.001f;
            if (!Physics::rayOccluded(min + cur - pad, min + neighbor + pad, Lighting::rootNode)) {
                int j = pointToIndex(neighbor.x, neighbor.y, neighbor.z, ny, nz);
                queue.push(j);
                lightGrid.values[j].valid = true;
            }
        }
    }
    // initialize and bake lightmaps
    forEachObj([](Object& obj) {
        MeshComponent* mesh = obj.getComponent<MeshComponent>();
        if (!mesh) return;
        LightMapComponent* lm = obj.getComponent<LightMapComponent>();
        if (!lm) return;

        Lighting::initializeLightmap(lm, mesh);
    });
}

}
