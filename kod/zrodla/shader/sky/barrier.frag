#version 450

#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive    : enable

#include "scene.glsl"

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };

layout(push_constant, std430) uniform UboPush {
  vec4  boltA[2]; // direction from the middle of the dome, brightness
  vec4  boltB[2]; // direction, seed
  float time;
  float strength;
  float fall;     // 0 - stands, 1 - gone
  float padd;
  } push;

layout(location = 0) in  vec3 inPos;
layout(location = 1) in  vec3 inNormal;

layout(location = 0) out vec4 outColor;

float hash(vec3 p) {
  p  = fract(p*vec3(0.1031,0.1030,0.0973));
  p += dot(p, p.yxz+33.33);
  return fract((p.x+p.y)*p.z);
  }

float noise(vec3 p) {
  vec3 i = floor(p);
  vec3 f = fract(p);
  f = f*f*(3.0-2.0*f);
  return mix(mix(mix(hash(i+vec3(0,0,0)),hash(i+vec3(1,0,0)),f.x),
                 mix(hash(i+vec3(0,1,0)),hash(i+vec3(1,1,0)),f.x),f.y),
             mix(mix(hash(i+vec3(0,0,1)),hash(i+vec3(1,0,1)),f.x),
                 mix(hash(i+vec3(0,1,1)),hash(i+vec3(1,1,1)),f.x),f.y),f.z);
  }

float fbm(vec3 p) {
  float v = 0.0, a = 0.5;
  for(int i=0; i<4; ++i) {
    v += a*noise(p);
    p  = p*2.03+vec3(17.1,9.2,5.7);
    a *= 0.5;
    }
  return v;
  }

// thin line, where the noise crosses its middle
float vein(vec3 p, float width) {
  float n = fbm(p)-0.47;
  return width/(abs(n)+width);
  }

float bolt(vec3 dir, vec4 a, vec4 b) {
  if(a.w<=0.0)
    return 0.0;
  const float seed = b.w;
  vec3  w = vec3(noise(dir*9.0+seed),noise(dir*9.0+seed+31.0),noise(dir*9.0+seed+67.0))-0.5;
  w += 0.45*(vec3(noise(dir*31.0+seed),noise(dir*31.0+seed+11.0),noise(dir*31.0+seed+23.0))-0.5);
  w += 0.20*(vec3(noise(dir*90.0+seed),noise(dir*90.0+seed+13.0),noise(dir*90.0+seed+29.0))-0.5);
  const vec3  d   = normalize(dir+w*0.22);
  const vec3  n   = normalize(cross(a.xyz,b.xyz));
  const float len = acos(clamp(dot(a.xyz,b.xyz),-1.0,1.0));
  const vec3  t   = cross(n,a.xyz);
  const float x   = atan(dot(d,t),dot(d,a.xyz))/max(len,0.001);
  const float cap = smoothstep(-0.02,0.03,x)*(1.0-smoothstep(0.75,1.0,x));
  const float r   = abs(dot(d,n));
  const float core = 0.0009/(r+0.0009);
  const float halo = 0.010/(r+0.010);
  return (core*2.4+halo*halo*0.55)*cap*a.w;
  }

void main() {
  const vec3  view = normalize(scene.camPos-inPos);
  const vec3  norm = normalize(inNormal);
  const float rim  = pow(1.0-abs(dot(view,norm)),2.0);
  const float t    = push.time;

  // flowing veil
  const vec3  p    = inPos/9000.0;
  const vec3  flow = vec3(fbm(p*0.7+vec3(0,t*0.021,t*0.013)),
                          fbm(p*0.7+vec3(5.2,-t*0.017,1.3)),
                          fbm(p*0.7+vec3(t*0.015,2.8,-7.1)));
  const vec3  q    = p+flow*1.7;
  const float veil = smoothstep(0.30,0.85,fbm(q*1.3+vec3(0,-t*0.03,0)));

  // web of energy: some places are alive, others are calm
  const float live = smoothstep(0.42,0.70,noise(p*0.55+vec3(t*0.030,-t*0.022,t*0.017)));
  const float web  = pow(vein(q*1.9+vec3(t*0.035,0,-t*0.02),0.012),1.6);
  const float fine = pow(vein(q*4.7-vec3(0,t*0.05,0),0.010),2.0);
  const float puls = 0.75+0.25*sin(t*1.7+fbm(p)*14.0);

  const vec3 cVeil = vec3(0.10,0.26,0.62);
  const vec3 cRim  = vec3(0.26,0.34,0.95);
  const vec3 cWeb  = vec3(0.45,0.72,1.00);
  const vec3 cBolt = vec3(0.80,0.88,1.00);

  vec3 lum = cVeil*(0.045+0.17*veil);
  lum += cRim*rim*(0.05+0.13*veil);
  lum += cWeb*(web*0.30+fine*0.12)*(0.12+live)*puls;

  // lightnings
  const vec3 dir = normalize(inPos-vec3(-4000,-9000,-6000));
  float flash = 0.0;
  for(int i=0; i<2; ++i) {
    lum   += cBolt*bolt(dir,push.boltA[i],push.boltB[i]);
    flash += push.boltA[i].w*pow(max(dot(dir,normalize(push.boltA[i].xyz+push.boltB[i].xyz)),0.0),10.0);
    }
  lum += (cVeil*0.45+cWeb*web*0.35)*flash;

  // fall of the barrier: it burns out from the top, edges of the holes glow
  if(push.fall>0.0) {
    const float k = fbm(p*1.6)*0.75+0.25*(1.0-clamp(inPos.y/37000.0,0.0,1.0));
    const float d = k-push.fall*1.05;
    lum  = d>0.0 ? lum*(1.0+2.0*push.fall) : vec3(0);
    lum += cBolt*0.9*exp(-abs(d)*55.0)*smoothstep(0.0,0.1,push.fall)*(1.0-smoothstep(0.85,1.0,push.fall));
    }

  // same look at day and at night: value is already behind the exposure
  const float day  = mix(1.0,0.6,scene.isNight);
  // close wall must not cover the whole screen
  const float near = mix(0.06,1.0,smoothstep(1500.0,14000.0,length(scene.camPos-inPos)));
  outColor = vec4(lum*push.strength*day*near, 1.0);
  }
