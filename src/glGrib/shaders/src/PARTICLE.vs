
#include "version.h"

// Trails : instance = segment of a particle trail, read from the ring buffer

#include "particle/buffer_index.h"

layout (std430, binding=particle_trail_idx) buffer particle_trail
{
  vec4 trail[];
};

out
#include "PARTICLE_VS.h"

uniform mat4 MVP;
uniform int K;
uniform int head;
uniform float fade;
uniform float opacity;

#include "schmidt.h"
#include "projection.h"
#include "scale.h"
#include "linevertex.h"

vec2 lonlat (vec3 p)
{
  return vec2 (atan (p.y, p.x), asin (clamp (p.z, -1.0f, 1.0f)));
}

void main ()
{
  int p = gl_InstanceID / (K - 1);
  int s = gl_InstanceID % (K - 1);   // 0 : newest segment

  vec4 a = trail[p * K + (head - s - 1 + 2 * K) % K];   // Older end
  vec4 b = trail[p * K + (head - s + K) % K];           // Newer end
  vec3 c = s > 0 ? trail[p * K + (head - s + 1 + K) % K].xyz : normalize (2.0f * b.xyz - a.xyz);

  float alpha = ((a.w > 0.0f) && (b.w > 0.0f)) ? opacity * pow (1.0f - float (s) / float (K - 1), fade) : 0.0f;

  vec3 pos;
  float dist;

  getLineVertex (lonlat (a.xyz), lonlat (b.xyz), lonlat (c),
                 0.0f, 0.0f, 1.0f, false, 0.0f, 0.0f, pos, dist, alpha);

  particle_vs.alpha = alpha;
  particle_vs.norm = b.w;
  particle_vs.normal = lineNormal (lonlat (a.xyz), lonlat (b.xyz));

  gl_Position = MVP * vec4 (pos, 1);
}
