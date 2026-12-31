VECTOR_VS
{
  float fragmentVal;
  vec3 fragmentPos;
  float dash;                  // Position along a dashed line (one dash per unit)
  float dash_end;              // End of the dashed part ; 0 : no dashes
  vec3 cap;                    // Lines with a width (thickline.h)
} vector_vs;
