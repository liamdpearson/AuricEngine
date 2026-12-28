# Auric Engine

![GitHub top language](https://img.shields.io/github/languages/top/liamdpearson/AuricEngine?color=blue) ![GitHub Repo stars](https://img.shields.io/github/stars/liamdpearson/AuricEngine?style=flat&color=%3b3b3b)


This project is still in its early stages of development. I doubt it will ever be finished. It is mainly just for fun because I like the look of old school graphics.

<p align="left">
  <img src="images/1.png" width="700">
</p>

### Demo #1 Nov 29:
https://www.youtube.com/watch?v=PBg-c9Rjqrc

## Third Party Libraries
- OpenGL 3.3 with GLFW and GLAD
- glm for linear algebra types like vec3 and mat4
- sol2 for scripting in lua
- nlohmann json for parsing scene files
- miniaudio for audio
- stb for image loading
- ufbx for .fbx loading
- xatlas for generating light map UV


## Features
- Object hierarchy using 4x4 world matrices
- Component based system with components: Mesh, Camera, Audiosource, Script, Rig, Collider, Capsule collider, Light map, and Glow
- UI hierarchy with types: UIImage and UIText as children of UIElement
- Basic collisions and raycasting for capsules
- BVH for raycasting against static meshes
- Baked light maps for static meshes with point, line, and rectangle lights
- Flood filled light grid for dynamic meshes containing light value and dominant light direction
- Mesh support from .obj and .fbx files
- Armature and animation support from .fbx files
- Bone parenting support for children of rigged objects
- Ability to have multiple cameras and draw from whichever you want
- Scripting with lua exposing 7 engine systems (animation, physics, audio, input, UI, camera, object transforms)
- 2D sound with volume and loop control
- 3D sound with volume, falloff, and loop control
- Decals with scale and depth control


## Code Structure
```text
engine/
├── include/
│   ├── core/
│   │   ├── animation.h
│   │   ├── audio.h
│   │   ├── constants.h
│   │   ├── input.h
│   │   └── scripts.h
│   ├── lighting/
│   │   ├── lighting.h
│   │   └── lightmap.h
│   ├── physics/
│   │   ├── collisions.h
│   │   ├── raycast.h
│   │   └── types.h
│   ├── render/
│   │   ├── decals.h
│   │   ├── graphics.h
│   │   └── window.h
│   ├── scene/
│   │   ├── assets.h
│   │   ├── load.h
│   │   ├── mesh.h
│   │   └── object.h
│   └── ui/
│       └── ui.h
├── src/
│   ├── core/
│   │   ├── animation.cpp
│   │   ├── audio.cpp
│   │   ├── audio_internal.h
│   │   ├── input.cpp
│   │   ├── scripts.cpp
│   │   └── scripts_internal.h
│   ├── lighting/
│   │   ├── lighting.cpp
│   │   └── lightmap.cpp
│   ├── physics/
│   │   ├── collisions.cpp
│   │   └── raycast.cpp
│   ├── render/
│   │   ├── decals.cpp
│   │   ├── graphics.cpp
│   │   └── window.cpp
│   ├── scene/
│   │   ├── assets.cpp
│   │   ├── load.cpp
│   │   ├── mesh.cpp
│   │   └── object.cpp
│   └── ui/
│       └── ui.cpp
└── main.cpp
```


## How to build yourself and run the test scene
### Windows
Prerequisites: MinGW/GCC, git, and CMake 3.16 or newer.
1. git clone https://github.com/liamdpearson/AuricEngine
2. cd AuricEngine
3. cmake -S . -B build -G "MinGW Makefiles"
4. cmake --build build
5. ./release

### Linux
Prerequisites: GCC, git, CMake 3.16 or newer, and OpenGL dev files.
1. git clone https://github.com/liamdpearson/AuricEngine
2. cd AuricEngine
3. cmake -S . -B build
4. cmake --build build
5. ./release

*If you can't look around while shooting you need to turn off Mouse Pad: Disable While Typing on your OS*

## TO DO:
- Add a particle system
- Add a multiplayer system
- Make an editor
- Add a way to cache a scenes light data 
- Add more basic collisions
