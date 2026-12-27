#version 450

#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive    : enable

#include "scene.glsl"

out gl_PerVertex {
  vec4 gl_Position;
  };

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };

layout(location = 0) in vec3 inPos;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec2 inUV;
layout(location = 3) in uint inColor;

layout(location = 0) out vec3 outPos;
layout(location = 1) out vec3 outNormal;

void main() {
  outPos      = inPos;
  outNormal   = inNormal;
  gl_Position = scene.viewProject*vec4(inPos,1.0);
  // the dome is wider than the far plane
  gl_Position.z = min(gl_Position.z, gl_Position.w*0.999999);
  }
