
// Largest packed value (2^bits - 1); a float, so that 32 bits do not overflow
uniform float Nmax = 255.0;

float unpack (float v, float vmin, float vmax)
{
  return vmin + (vmax - vmin) * (Nmax * v - 1.0) / (Nmax - 1.0);
}
