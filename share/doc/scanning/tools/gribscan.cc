// Write GRIB files for check.sh
//
//   gribscan scan IN OUT I J C A
//     the first message of IN (lat/lon or regular Gaussian grid, usual order : from north to
//     south, from west to east) with iScansNegatively=I, jScansPositively=J,
//     jPointsAreConsecutive=C, alternativeRowScanning=A : same field, other order of the values
//   gribscan gauss OUT EDITION N NI regular|reduced COMP
//     a smooth field (COMP = 0 .. 2) on a global Gaussian grid of 2 N rows of NI points; the
//     reduced one has an array pl whose values are all NI

#include <eccodes.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

static void check (int err, const char * what)
{
  if (err)
    {
      fprintf (stderr, "%s : %s\n", what, codes_get_error_message (err));
      exit (1);
    }
}

#define CHECK(x) check (x, #x)

static void write (codes_handle * h, const char * file)
{
  const void * mess;
  size_t size;
  CHECK (codes_get_message (h, &mess, &size));
  FILE * fp = fopen (file, "wb");
  if ((fp == nullptr) || (fwrite (mess, 1, size, fp) != size) || fclose (fp))
    check (CODES_IO_PROBLEM, file);
}

static int scan (char ** argv)
{
  FILE * fp = fopen (argv[0], "rb");
  if (fp == nullptr)
    check (CODES_IO_PROBLEM, argv[0]);
  int err = 0;
  codes_handle * h = codes_handle_new_from_file (nullptr, fp, PRODUCT_GRIB, &err);
  check (err, argv[0]);
  fclose (fp);

  const long fi = atol (argv[2]), fj = atol (argv[3]), fc = atol (argv[4]), fa = atol (argv[5]);

  long Ni, Nj;
  CHECK (codes_get_long (h, "Ni", &Ni));
  CHECK (codes_get_long (h, "Nj", &Nj));
  size_t n = Ni * Nj;
  std::vector<double> v (n), w (n);
  CHECK (codes_get_double_array (h, "values", v.data (), &n));

  // Walk along the points in the order of the new message
  long i = fi ? Ni - 1 : 0, j = fj ? 0 : Nj - 1; // j : from the south
  long di = fi ? -1 : +1, dj = fj ? +1 : -1;
  for (size_t k = 0; k < n; k++)
    {
      w[k] = v[(Nj - 1 - j) * Ni + i];
      long & fast = fc ? j : i, & slow = fc ? i : j;
      long & dfast = fc ? dj : di, & dslow = fc ? di : dj;
      const long nfast = fc ? Nj : Ni;
      fast += dfast;
      if ((fast < 0) || (fast >= nfast))
        {
          slow += dslow;
          if (fa)
            {
              fast -= dfast;
              dfast = - dfast;
            }
          else
            {
              fast = dfast > 0 ? 0 : nfast - 1;
            }
        }
    }

  long la1, la2, lo1, lo2;
  CHECK (codes_get_long (h, "latitudeOfFirstGridPoint", &la1));
  CHECK (codes_get_long (h, "latitudeOfLastGridPoint", &la2));
  CHECK (codes_get_long (h, "longitudeOfFirstGridPoint", &lo1));
  CHECK (codes_get_long (h, "longitudeOfLastGridPoint", &lo2));
  if (fj)
    std::swap (la1, la2);
  if (fi)
    std::swap (lo1, lo2);
  CHECK (codes_set_long (h, "latitudeOfFirstGridPoint", la1));
  CHECK (codes_set_long (h, "latitudeOfLastGridPoint", la2));
  CHECK (codes_set_long (h, "longitudeOfFirstGridPoint", lo1));
  CHECK (codes_set_long (h, "longitudeOfLastGridPoint", lo2));
  CHECK (codes_set_long (h, "iScansNegatively", fi));
  CHECK (codes_set_long (h, "jScansPositively", fj));
  CHECK (codes_set_long (h, "jPointsAreConsecutive", fc));
  if (fa)
    CHECK (codes_set_long (h, "alternativeRowScanning", fa));
  CHECK (codes_set_double_array (h, "values", w.data (), n));

  write (h, argv[1]);
  codes_handle_delete (h);
  return 0;
}

static int gauss (char ** argv)
{
  const int edition = atoi (argv[1]);
  const long N = atol (argv[2]), Ni = atol (argv[3]), Nj = 2 * N;
  const bool reduced = strcmp (argv[4], "reduced") == 0;
  const int comp = atoi (argv[5]);

  const std::string sample = std::string (reduced ? "reduced" : "regular") + "_gg_sfc_grib" + std::to_string (edition);
  codes_handle * h = codes_grib_handle_new_from_samples (nullptr, sample.c_str ());
  if (h == nullptr)
    check (CODES_INVALID_ARGUMENT, sample.c_str ());

  std::vector<double> lat (Nj), v (Ni * Nj);
  CHECK (codes_get_gaussian_latitudes (N, lat.data ()));

  CHECK (codes_set_long (h, "N", N));
  CHECK (codes_set_long (h, "Nj", Nj));
  if (reduced)
    {
      std::vector<long> pl (Nj, Ni);
      CHECK (codes_set_long_array (h, "pl", pl.data (), Nj));
    }
  else
    {
      CHECK (codes_set_long (h, "Ni", Ni));
      CHECK (codes_set_double (h, "iDirectionIncrementInDegrees", 360.0 / Ni));
    }
  CHECK (codes_set_double (h, "latitudeOfFirstGridPointInDegrees", lat[0]));
  CHECK (codes_set_double (h, "latitudeOfLastGridPointInDegrees", lat[Nj-1]));
  CHECK (codes_set_double (h, "longitudeOfFirstGridPointInDegrees", 0.0));
  CHECK (codes_set_double (h, "longitudeOfLastGridPointInDegrees", 360.0 - 360.0 / Ni));
  CHECK (codes_set_long (h, "bitsPerValue", 16));

  for (long j = 0; j < Nj; j++)
    for (long i = 0; i < Ni; i++)
      {
        const double x = 2.0 * M_PI * i / Ni, y = lat[j] * M_PI / 180.0;
        v[j*Ni+i] = comp == 0 ? 280.0 + 20.0 * std::sin (3.0 * x) * std::cos (y) + 10.0 * std::sin (2.0 * y + x)
                  : comp == 1 ? 20.0 * std::cos (y) + 5.0 * std::sin (2.0 * x)
                  : 10.0 * std::cos (y) * std::sin (4.0 * x);
      }
  CHECK (codes_set_double_array (h, "values", v.data (), v.size ()));

  write (h, argv[0]);
  codes_handle_delete (h);
  return 0;
}

int main (int argc, char * argv[])
{
  if ((argc == 8) && (strcmp (argv[1], "scan") == 0))
    return scan (argv + 2);
  if ((argc == 8) && (strcmp (argv[1], "gauss") == 0))
    return gauss (argv + 2);
  fprintf (stderr, "Usage: gribscan scan IN OUT I J C A | gribscan gauss OUT EDITION N NI regular|reduced COMP\n");
  return 1;
}
