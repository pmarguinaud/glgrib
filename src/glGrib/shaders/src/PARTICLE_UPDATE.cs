#include "version.h"

// Advection of the particles : midpoint step on the sphere, random respawn

layout (local_size_x = 256) in;

const float pi = 3.1415926;

#include "particle/buffer_index.h"
#include "particle/wind.h"
#include "random.h"

layout (std430, binding=particle_state_idx) buffer particle_state
{
  vec4 state[];   // Position (unit sphere), age (frames)
};

layout (std430, binding=particle_trail_idx) buffer particle_trail
{
  vec4 trail[];   // K positions per particle (ring buffer), speed (0 : hidden)
};

uniform int N;
uniform int Nactive;      // Particles with a larger index are hidden
uniform vec3 cap_c;       // Respawn cap : centre and cosine of the radius
uniform float cap_cos;
uniform int K;
uniform int head;         // Slot of the new position
uniform int frame;
uniform int seed;
uniform float dta;        // dt / Earth radius
uniform float lifetime;
uniform float droprate;
uniform float dropbump;
uniform float speedmax;

float rand (uint i, uint k)
{
  return floatConstruct (hash (uvec4 (i, uint (frame), uint (seed), k)));
}

void main ()
{
  uint i = gl_GlobalInvocationID.x;
  if (i >= uint (N))
    return;

  vec3 p = state[i].xyz;
  float age = state[i].w;   // < 0 : hidden

  if (i >= uint (Nactive))
    {
      if (age >= 0.0f)
        {
          state[i] = vec4 (p, -1.0f);
          for (int k = 0; k < K; k++)
            trail[i * uint (K) + uint (k)] = vec4 (p, 0.0f);
        }
      return;
    }

  vec4 w0 = windAt (p);
  vec3 pm = normalize (p + 0.5f * dta * w0.xyz);
  vec4 w1 = windAt (pm);
  vec3 pn = normalize (p + dta * w1.xyz);
  float speed = length (w1.xyz);

  bool ok = (age >= 0.0f) && (dot (pn, cap_c) >= cap_cos) && (w0.a > 0.99f) && (w1.a > 0.99f) && (speed > 0.0f) && (windAt (pn).a > 0.99f);
  float drop = 1.0f / lifetime + droprate + dropbump * speed / speedmax;

  if (ok && (rand (i, 0u) >= drop))
    {
      state[i] = vec4 (pn, age + 1.0f);
      trail[i * uint (K) + uint (head)] = vec4 (pn, speed);
      return;
    }

  // Respawn at a random place, uniform in area; retry on the next frame if outside the domain
  for (uint k = 1u; k <= 4u; k++)
    {
      // Uniform in the cap
      float z = 1.0f - rand (i, 2u * k) * (1.0f - cap_cos);
      float phi = 2.0f * pi * rand (i, 2u * k + 1u);
      float r = sqrt (max (0.0f, 1.0f - z * z));
      vec3 e1 = normalize (abs (cap_c.z) < 0.9f ? cross (cap_c, vec3 (0.0f, 0.0f, 1.0f)) : cross (cap_c, vec3 (1.0f, 0.0f, 0.0f)));
      vec3 e2 = cross (cap_c, e1);
      vec3 q = z * cap_c + r * (cos (phi) * e1 + sin (phi) * e2);
      if (windAt (q).a > 0.99f)
        {
          p = q;
          break;
        }
    }

  state[i] = vec4 (p, 0.0f);
  for (int k = 0; k < K; k++)
    trail[i * uint (K) + uint (k)] = vec4 (p, 0.0f);
}
