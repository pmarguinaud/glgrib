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

// Even density : G x G cells of equal area, in the Lambert azimuthal equal-area projection
// centred on the cap (radius cell_R in the projection); element 0 : number of occupied cells

layout (std430, binding=particle_count0_idx) buffer particle_count0
{
  uint count_prev[];
};

layout (std430, binding=particle_count1_idx) buffer particle_count1
{
  uint count_cur[];
};

uniform bool even;
uniform int G;
uniform float cell_R;
uniform float crowd;

// Basis of the tangent plane at cap_c, set in main
vec3 cap_e1 = vec3 (0.0f), cap_e2 = vec3 (0.0f);

int cell (vec3 p)
{
  float c = dot (p, cap_c);
  float k = sqrt (2.0f / max (1.0f + c, 1e-6f));
  vec2 xy = k * vec2 (dot (p, cap_e1), dot (p, cap_e2)) / cell_R;   // In [-1,1] in the cap
  ivec2 ij = clamp (ivec2 (floor (0.5f * (xy + 1.0f) * float (G))), ivec2 (0), ivec2 (G - 1));
  return 1 + ij.y * G + ij.x;
}

void countParticle (vec3 p)
{
  uint n = atomicAdd (count_cur[cell (p)], 1u);
  if (n == 0u)
    atomicAdd (count_cur[0], 1u);
}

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

  cap_e1 = normalize (abs (cap_c.z) < 0.9f ? cross (cap_c, vec3 (0.0f, 0.0f, 1.0f)) : cross (cap_c, vec3 (1.0f, 0.0f, 0.0f)));
  cap_e2 = cross (cap_c, cap_e1);

  // Mean number of particles per occupied cell (previous frame)
  float mean = float (Nactive) / float (max (1u, count_prev[0]));

  vec4 w0 = windAt (p);
  vec3 pm = normalize (p + 0.5f * dta * w0.xyz);
  vec4 w1 = windAt (pm);
  vec3 pn = normalize (p + dta * w1.xyz);
  float speed = length (w1.xyz);

  bool ok = (age >= 0.0f) && (dot (pn, cap_c) >= cap_cos) && (w0.a > 0.99f) && (w1.a > 0.99f) && (speed > 0.0f) && (windAt (pn).a > 0.99f);
  float drop = 1.0f / lifetime + droprate + dropbump * speed / speedmax;

  // Crowded cell (convergence zones) : drop more, in proportion to the excess
  if (even && ok)
    {
      float n = float (count_prev[cell (pn)]);
      if (n > crowd * mean)
        drop += 0.05f * (n / (crowd * mean) - 1.0f);
    }

  if (ok && (rand (i, 0u) >= drop))
    {
      state[i] = vec4 (pn, age + 1.0f);
      trail[i * uint (K) + uint (head)] = vec4 (pn, speed);
      countParticle (pn);
      return;
    }

  // Respawn at a random place, uniform in area; with even density, in the emptiest cell
  // among several candidates; retry on the next frame if outside the domain
  uint best = 0xffffffffu;
  uint M = even ? 8u : 4u;
  for (uint k = 1u; k <= M; k++)
    {
      // Uniform in the cap
      float z = 1.0f - rand (i, 2u * k) * (1.0f - cap_cos);
      float phi = 2.0f * pi * rand (i, 2u * k + 1u);
      float r = sqrt (max (0.0f, 1.0f - z * z));
      vec3 q = z * cap_c + r * (cos (phi) * cap_e1 + sin (phi) * cap_e2);
      if (windAt (q).a <= 0.99f)
        continue;
      if (! even)
        {
          p = q;
          break;
        }
      uint n = count_prev[cell (q)];
      if (n < best)
        {
          best = n;
          p = q;
        }
      if (n == 0u)
        break;
    }

  state[i] = vec4 (p, 0.0f);
  for (int k = 0; k < K; k++)
    trail[i * uint (K) + uint (k)] = vec4 (p, 0.0f);
  countParticle (p);
}
