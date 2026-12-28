#include <glad/glad.h>
#include <glm/ext/quaternion_common.hpp>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/random.hpp>

#include "include/physics/raycast.h"
#include "include/render/decals.h"
#include "include/render/graphics.h"
#include <cstdlib>
#include <glm/gtc/type_ptr.hpp>
#include <glm/matrix.hpp>


namespace Auric::Render
{

unsigned int decalProgram;

int decalModelLoc, decalProjLoc, decalViewLoc;
int screenLightingLoc, screenDepthLoc, decalTexLoc, invDecalModelLoc, invViewProjLoc;

const char* decalVertShader = R"glsl(
#version 330 core
layout (location = 0) in vec3 aPos;

uniform mat4 model;
uniform mat4 projection;
uniform mat4 view;

void main() {
    vec4 pos = vec4(aPos, 1.0);
    gl_Position = projection * view * model * pos;
}
)glsl";

const char* decalFragShader = R"glsl(
#version 330 core
out vec4 FragColor;

uniform sampler2D screenLighting;
uniform sampler2D screenDepth;
uniform sampler2D decalTex;
uniform mat4 invDecalModel;
uniform mat4 invViewProj;

vec3 worldPosFromDepth(vec2 uv) {
    float depth = texture(screenDepth, uv).r;
    vec4 ndc = vec4(vec3(uv, depth) * 2.0 - 1.0, 1.0);
    vec4 world = invViewProj * ndc;
    return world.xyz / world.w;
}

void main() {
    vec2 uv = gl_FragCoord.xy /vec2(textureSize(screenDepth, 0));
    vec3 worldPos = worldPosFromDepth(uv);

    vec3 local = vec3(invDecalModel * vec4(worldPos, 1.0));
    if (abs(local.x) > 0.5) discard;
    if (abs(local.y) > 0.5) discard;
    if (abs(local.z) > 0.5) discard;

    vec2 decalUV = local.xy + 0.5;

    vec4 t = texture(decalTex, decalUV);
    
    vec3 lit = texture(screenLighting, uv).rgb;
    FragColor = vec4(t.rgb * lit, t.a);
}
)glsl";

std::vector<float> cubeVerts {
    -0.5f, -0.5f, -0.5f,
    -0.5f, -0.5f,  0.5f,
    -0.5f,  0.5f, -0.5f,
    -0.5f,  0.5f,  0.5f,
     0.5f, -0.5f, -0.5f,
     0.5f, -0.5f,  0.5f,
     0.5f,  0.5f, -0.5f,
     0.5f,  0.5f,  0.5f,
};

std::vector<unsigned int> cubeIdx {
    0, 1, 3,  0, 3, 2,   // -X
    4, 6, 7,  4, 7, 5,   // +X
    0, 4, 5,  0, 5, 1,   // -Y
    2, 3, 7,  2, 7, 6,   // +Y
    0, 2, 6,  0, 6, 4,   // -Z
    1, 5, 7,  1, 7, 3    // +Z
};

unsigned int decalVAO, decalVBO, decalEBO;

std::vector<Decal> decals = {};

void createDecal(RaycastHit rayHit, unsigned int texture, float scaleX,
                 float scaleY, float depth, bool randomOrientation)
{
    glm::vec3 up;
    if (randomOrientation) {
        do {
            up = glm::sphericalRand(1.0f);
        } while (glm::abs(glm::dot(rayHit.norm, up)) > 0.999f);
    } else {
        up = rayHit.norm.y > 0.99f ? glm::vec3{1.0f, 0.0f, 0.0f} : glm::vec3{0.0f, 1.0f, 0.0f}; 
    }

    glm::mat4 world = glm::inverse(glm::lookAt(rayHit.pos, rayHit.pos + rayHit.norm, up));
    world = glm::scale(world, glm::vec3(scaleX, scaleY, depth));
    
    decals.push_back(Decal{world, glm::inverse(world), texture});
}

void initDecalRenderVars()
{
    glGenVertexArrays(1, &decalVAO);
    glGenBuffers(1, &decalVBO);
    glGenBuffers(1, &decalEBO);

    glBindVertexArray(decalVAO);

    glBindBuffer(GL_ARRAY_BUFFER, decalVBO);
    glBufferData(GL_ARRAY_BUFFER, 
            cubeVerts.size() * sizeof(float), 
            cubeVerts.data(), GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, decalEBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, 
            cubeIdx.size() * sizeof(unsigned int), 
            cubeIdx.data(), GL_STATIC_DRAW);

    const GLsizei stride = 3 * sizeof(float);
    // pos
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
    glEnableVertexAttribArray(0);
}

void buildDecalProgram()
{
    decalProgram = Render::linkShaderProgram(decalVertShader, decalFragShader);

    decalModelLoc = glGetUniformLocation(decalProgram, "model");
    decalProjLoc = glGetUniformLocation(decalProgram, "projection");
    decalViewLoc = glGetUniformLocation(decalProgram, "view");

    screenLightingLoc = glGetUniformLocation(decalProgram, "screenLighting");
    screenDepthLoc = glGetUniformLocation(decalProgram, "screenDepth");
    decalTexLoc = glGetUniformLocation(decalProgram, "decalTex");
    invDecalModelLoc = glGetUniformLocation(decalProgram, "invDecalModel");
    invViewProjLoc = glGetUniformLocation(decalProgram, "invViewProj");
}

void drawDecals()
{
    glUseProgram(decalProgram);
    glBindVertexArray(decalVAO);
    glUniformMatrix4fv(decalProjLoc, 1, GL_FALSE, glm::value_ptr(Render::projection));
    glUniformMatrix4fv(decalViewLoc, 1, GL_FALSE, glm::value_ptr(Render::view));

    glUniformMatrix4fv(invViewProjLoc, 1, GL_FALSE,
                       glm::value_ptr(glm::inverse(Render::projection * Render::view)));
    
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, Render::screenLighting);
    glUniform1i(screenLightingLoc, 1);

    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, Render::screenDepth);
    glUniform1i(screenDepthLoc, 2);


    for (Decal decal : decals) {
        glUniformMatrix4fv(decalModelLoc, 1, GL_FALSE, glm::value_ptr(decal.world));
        glUniformMatrix4fv(invDecalModelLoc, 1, GL_FALSE, glm::value_ptr(decal.invWorld));

        glActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_2D, decal.texture);
        glUniform1i(decalTexLoc, 3);

        glDrawElements(GL_TRIANGLES, 36, GL_UNSIGNED_INT, 0);
    }
}

}
