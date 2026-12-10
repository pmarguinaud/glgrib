/* mask IN OUT LAT1 LAT2 LON1 LON2 : copy of a GRIB field with the points of the box set missing */
#include <stdio.h>
#include <stdlib.h>
#include <eccodes.h>

int main (int argc, char * argv[])
{
  if (argc != 7)
    {
      fprintf (stderr, "usage: mask IN OUT LAT1 LAT2 LON1 LON2\n");
      return 1;
    }
  double lat1 = atof (argv[3]), lat2 = atof (argv[4]), lon1 = atof (argv[5]), lon2 = atof (argv[6]);
  FILE * in = fopen (argv[1], "rb");
  int err = 0;
  codes_handle * h = codes_handle_new_from_file (NULL, in, PRODUCT_GRIB, &err);
  size_t n = 0;
  codes_get_size (h, "values", &n);
  double * lat = malloc (n * sizeof (double)), * lon = malloc (n * sizeof (double)), * val = malloc (n * sizeof (double));
  codes_grib_get_data (h, lat, lon, val);
  double miss = 9999.0;
  int k = 0;
  for (size_t i = 0; i < n; i++)
    {
      double x = lon[i] > 180.0 ? lon[i] - 360.0 : lon[i];
      if ((lat[i] >= lat1) && (lat[i] <= lat2) && (x >= lon1) && (x <= lon2))
        {
          val[i] = miss;
          k++;
        }
    }
  codes_set_long (h, "bitmapPresent", 1);
  codes_set_double (h, "missingValue", miss);
  codes_set_double_array (h, "values", val, n);
  const void * buf; size_t len;
  codes_get_message (h, &buf, &len);
  FILE * out = fopen (argv[2], "wb");
  fwrite (buf, 1, len, out);
  fclose (out);
  fprintf (stderr, "%d points set missing out of %zu\n", k, n);
  return 0;
}
