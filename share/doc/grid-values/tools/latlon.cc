// Writes OUT_lat.grb and OUT_lon.grb : the grid of the first message of IN, each point having its
// own latitude or longitude (as computed by ecCodes) for value
//   latlon IN OUT
#include <eccodes.h>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

int main (int argc, char * argv[])
{
  if (argc != 3)
    {
      fprintf (stderr, "Usage: %s IN OUT\n", argv[0]);
      return 1;
    }
  FILE * fp = fopen (argv[1], "r");
  if (fp == nullptr)
    {
      perror (argv[1]);
      return 1;
    }
  int err = 0;
  codes_handle * h = codes_handle_new_from_file (nullptr, fp, PRODUCT_GRIB, &err);
  fclose (fp);
  CODES_CHECK (err, nullptr);

  size_t n;
  CODES_CHECK (codes_get_size (h, "values", &n), nullptr);
  std::vector<double> x[2];
  const char * key[2] = {"latitudes", "longitudes"}, * name[2] = {"lat", "lon"};
  for (int i = 0; i < 2; i++)
    {
      x[i].resize (n);
      CODES_CHECK (codes_get_double_array (h, key[i], x[i].data (), &n), nullptr);
    }
  for (double & lon : x[1])
    if (lon > 180.0)
      lon -= 360.0;

  for (int i = 0; i < 2; i++)
    {
      CODES_CHECK (codes_set_long (h, "bitmapPresent", 0), nullptr);
      CODES_CHECK (codes_set_long (h, "bitsPerValue", 24), nullptr);
      CODES_CHECK (codes_set_double_array (h, "values", x[i].data (), n), nullptr);
      const std::string file = std::string (argv[2]) + "_" + name[i] + ".grb";
      CODES_CHECK (codes_write_message (h, file.c_str (), "w"), nullptr);
    }
  codes_handle_delete (h);
  return 0;
}
