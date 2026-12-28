#include "include/scene/object.h"
#include <chrono>
#define STB_IMAGE_IMPLEMENTATION
#include "stb/stb_image.h"

#include "include/render/graphics.h"
#include "include/render/window.h"
#include "include/lighting/lighting.h"

#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>                  // vec3, mat4, basic types
#include <glm/gtc/matrix_transform.hpp> // perspective, lookAt, rotate, radians
#include <glm/gtc/type_ptr.hpp>         // value_ptr (hand a matrix to OpenGL)

#include <iostream>


// ptr to current camera
CameraComponent* currentCam;
float deltaTime = 0.0f;

namespace Auric::Render
{

double target_frame_duration;
std::chrono::steady_clock::time_point lastFrameTime = std::chrono::steady_clock::now();
std::chrono::steady_clock::time_point currentFrameTime = std::chrono::steady_clock::now();

unsigned int shaderProgram;

int modelLoc, projectionLoc, viewLoc, normalMatLoc, boneMatricesLoc, texScaleLoc;
int texLoc, lightMapLoc, lightModeLoc, lightDirLoc, objectLightLoc, glowColorLoc, glowIntensityLoc;

glm::mat4 view = glm::mat4{1.0f};
glm::mat4 projection = glm::mat4{1.0f};

unsigned int screenColor, screenLighting, screenDepth;

const char* vertexShaderSource = R"glsl(
#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec2 aTexCoord;
layout (location = 2) in vec3 aNormal;
layout (location = 3) in vec2 aLightMapCoord;
layout (location = 4) in uint aBoneIndices;
layout (location = 5) in vec4 aBoneWeights;

const int MAX_BONES = 128;

out vec2 TexCoord;
out vec3 Normal;
out vec2 LightMapCoord;
out vec3 FragPos;

uniform mat4 model;
uniform mat4 projection;
uniform mat4 view;
uniform mat3 normalMat;
uniform mat4 boneMatrices[MAX_BONES];
uniform float texScale;

void main()
{
    float total = aBoneWeights.x + aBoneWeights.y + aBoneWeights.z + aBoneWeights.w;

    vec4 pos;
    mat4 skin = mat4(1.0);
    if (total > 0.0001) {
        uint b0 = (aBoneIndices >> 24) & 0xFFu;
        uint b1 = (aBoneIndices >> 16) & 0xFFu;
        uint b2 = (aBoneIndices >>  8) & 0xFFu;
        uint b3 =  aBoneIndices        & 0xFFu;

        skin = 
            aBoneWeights.x * boneMatrices[int(b0)] +
            aBoneWeights.y * boneMatrices[int(b1)] +
            aBoneWeights.z * boneMatrices[int(b2)] +
            aBoneWeights.w * boneMatrices[int(b3)];
        pos = skin * vec4(aPos, 1.0);

    } else {
        pos = vec4(aPos, 1.0);
    }

    gl_Position = projection * view * model * pos;
    TexCoord = aTexCoord * texScale;
    LightMapCoord = aLightMapCoord;
    Normal = normalMat * mat3(skin) * aNormal;
    FragPos = vec3(model * pos);
}
)glsl";

const char* fragmentShaderSource = R"glsl(
#version 330 core
layout (location = 0) out vec4 FragColor;
layout (location = 1) out vec4 FragLighting;


in vec2 TexCoord;
in vec3 Normal;
in vec2 LightMapCoord;
in vec3 FragPos;

uniform sampler2D tex;
uniform int lightMode;
uniform vec3 lightDir;    // only used when lightMode = 0
uniform vec3 objectLight; // only used when lightMode = 0
uniform sampler2D lightMap; // only used when lightMode = 1
uniform vec3 glowColor; // only used when lightMode = 2
uniform float glowIntensity; // only used when lightMode = 2

void main()
{
    vec3 lit;

    if (lightMode == 0)
    {
        vec3 n = normalize(Normal);
        vec3 L = normalize(vec3(lightDir));

        vec3 diff = max(dot(n, L), 0.0) * objectLight;

        lit = objectLight * 0.8f + diff * 0.2f;
    }
    else if (lightMode == 1)
    {
        vec4 l = texture(lightMap, LightMapCoord);
        lit = l.rgb;
    }
    else if (lightMode == 2)
    {
        lit = glowColor * glowIntensity;
    }

    vec4 t = texture(tex, TexCoord);
    FragColor = vec4(t.rgb * lit, t.a);
    FragLighting = vec4(lit, 1.0);

}
)glsl";

// compiles glsl shader.
int compileShader(GLenum type, const char* src)
{
    unsigned int shader = glCreateShader(type);
    glShaderSource(shader, 1, &src, NULL);
    glCompileShader(shader);

    int success;
    char infoLog[1024] = {};
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success)
    {
        glGetShaderInfoLog(shader, sizeof(infoLog), NULL, infoLog);
        std::cout << "ERROR::SHADER::COMPILATION_FAILED\n" << infoLog << std::endl;
    }

    return shader;
}

// links shaders to shader program.
unsigned int linkShaderProgram(const char* vsSrc, const char* fsSrc)
{
    unsigned int vs = compileShader(GL_VERTEX_SHADER, vsSrc);
    unsigned int fs = compileShader(GL_FRAGMENT_SHADER, fsSrc);
    unsigned int sp = glCreateProgram();

    glAttachShader(sp, vs);
    glAttachShader(sp, fs);
    glLinkProgram(sp);

    int success;
    char infoLog[1024] = {};
    glGetProgramiv(sp, GL_LINK_STATUS, &success);
    if (!success)
    {
        // sp is a program name, so glGetShaderInfoLog raises GL_INVALID_OPERATION and
        // leaves infoLog untouched -- must be glGetProgramInfoLog.
        glGetProgramInfoLog(sp, sizeof(infoLog), NULL, infoLog);
        std::cout << "ERROR::SHADER::PROGRAM::LINK_FAILED\n" << infoLog << std::endl;
    }

    glDeleteShader(vs);
    glDeleteShader(fs);
    return sp;

}

// builds shader program and sets locations for shader variables.
void buildShaderProgram()
{
    shaderProgram = linkShaderProgram(vertexShaderSource, fragmentShaderSource);

    // vert shader uniforms
    modelLoc        = glGetUniformLocation(shaderProgram, "model");
    projectionLoc   = glGetUniformLocation(shaderProgram, "projection");
    viewLoc         = glGetUniformLocation(shaderProgram, "view");
    normalMatLoc    = glGetUniformLocation(shaderProgram, "normalMat");
    boneMatricesLoc = glGetUniformLocation(shaderProgram, "boneMatrices");
    texScaleLoc = glGetUniformLocation(shaderProgram, "texScale");

    // frag shader uniforms
    texLoc = glGetUniformLocation(shaderProgram, "tex");
    lightMapLoc = glGetUniformLocation(shaderProgram, "lightMap");
    lightModeLoc = glGetUniformLocation(shaderProgram, "lightMode");
    lightDirLoc = glGetUniformLocation(shaderProgram, "lightDir");
    objectLightLoc = glGetUniformLocation(shaderProgram, "objectLight");
    glowColorLoc = glGetUniformLocation(shaderProgram, "glowColor");
    glowIntensityLoc = glGetUniformLocation(shaderProgram, "glowIntensity");
}

std::pair<int, int> textureDimensions(const char* path)
{
    int tw = 0, th = 0, tch = 0;
    if (!stbi_info(path, &tw, &th, &tch)) {
        std::cout << "Failed to read texture dimensions of: " << path << '\n';
        return {0, 0};
    }
    return {tw, th};
}

// uses stb to load image files as textures.
unsigned int loadTexture(const char* src, bool pixelated, bool clampEdge)
{
    unsigned int texture;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);

    GLint wrap = clampEdge ? GL_CLAMP_TO_EDGE : GL_REPEAT;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER,
                    clampEdge ? GL_LINEAR : GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER,
                    pixelated ? GL_NEAREST : GL_LINEAR);

    int width, height, nrChannels;
    stbi_set_flip_vertically_on_load(true); // pngs are top down gl expects bottom up
    unsigned char* data = stbi_load(src, &width, &height, &nrChannels, 4);
    if (data)
    {   
        GLenum format = GL_RGBA;
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data);
        glGenerateMipmap(GL_TEXTURE_2D);
    } else {
        std::cout << "Failed to load texture: " << src << std::endl;
    }

    stbi_image_free(data);
    return texture;
}

unsigned int loadFboColorTexture(int width, int height, bool pixelated, bool clampEdge)
{
    unsigned int texture;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);

    GLenum format = GL_RGBA;
    glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, NULL);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER,
                    clampEdge ? GL_LINEAR : GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER,
                    pixelated ? GL_NEAREST : GL_LINEAR);

    return texture;
}

unsigned int loadFboDepthTexture(int width, int height, bool pixelated, bool clampEdge)
{
    unsigned int texture;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);

    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, width, 
                 height, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);

    GLint wrap = clampEdge ? GL_CLAMP_TO_EDGE : GL_REPEAT;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER,
                    clampEdge ? GL_LINEAR : GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER,
                    pixelated ? GL_NEAREST : GL_LINEAR);

    return texture;
}

// converts light map pixel rgb values to a texture.
unsigned int loadLightMap(std::vector<glm::vec3>& pixels, int width, int height)
{
    unsigned int lightMap;
    glGenTextures(1, &lightMap);
    glBindTexture(GL_TEXTURE_2D, lightMap);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16F, width, height, 0, GL_RGB, GL_FLOAT, pixels.data());

    return lightMap;
}

// creates proj and view matrices for the camera and sends them to shader locations.
// takes in cam as an argument so a scene can have multiple cameras.
void configureCamera(CameraComponent*& cam)
{
    int frameBuffWidth, frameBuffHeight;
    glfwGetFramebufferSize(window, &frameBuffWidth, &frameBuffHeight);

    projection = glm::perspective(
        glm::radians(cam->FOV),                          // fov
        (float)frameBuffWidth / (float)frameBuffHeight,  // window aspect ratio
        0.01f, 100.0f                                    // near and far clip dist
    );

    view = glm::lookAt(
        cam->pos,
        cam->pos + cam->front,
        cam->up
    );

    glUniformMatrix4fv(projectionLoc, 1, GL_FALSE, glm::value_ptr(projection));
    glUniformMatrix4fv(viewLoc,       1, GL_FALSE, glm::value_ptr(view));
}

void uploadMesh(MeshComponent* mesh)
{
    glGenVertexArrays(1, &mesh->VAO);
    glGenBuffers(1, &mesh->VBO);
    glGenBuffers(1, &mesh->EBO);

    glBindVertexArray(mesh->VAO); // start recording into the VAO

    glBindBuffer(GL_ARRAY_BUFFER, mesh->VBO);
    glBufferData(GL_ARRAY_BUFFER, 
            mesh->vertices.size() * sizeof(float), 
            mesh->vertices.data(), GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mesh->EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, 
            mesh->indices.size() * sizeof(unsigned int), 
            mesh->indices.data(), GL_STATIC_DRAW);

    const GLsizei stride = Constants::VERTEX_FLOATS * sizeof(float);
    // pos
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
    glEnableVertexAttribArray(0);
    // uv
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    // norm
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, stride, (void*)(5 * sizeof(float)));
    glEnableVertexAttribArray(2);
    // uv2
    glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, stride, (void*)(8 * sizeof(float)));
    glEnableVertexAttribArray(3);
    // bone indices
    glVertexAttribIPointer(4, 1, GL_UNSIGNED_INT, stride, (void*)(10 * sizeof(float)));
    glEnableVertexAttribArray(4);
    // bone weights
    glVertexAttribPointer(5, 4, GL_FLOAT, GL_FALSE, stride, (void*)(11 * sizeof(float)));
    glEnableVertexAttribArray(5);
}

}
