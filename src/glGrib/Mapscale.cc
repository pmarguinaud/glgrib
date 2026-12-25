#include "glGrib/Mapscale.h"
#include "glGrib/Shader.h"
#include "glGrib/Buffer.h"

#include <cmath>


namespace glGrib
{

void Mapscale::setup (const OptionsMapscale & o)
{
  opts = o;

  if (! o.on)
    return;

  nt = 2 * 4;

  Buffer<unsigned int> ind (3 * nt);

  for (int i = 0, ii = 0, jj = 0; i < 4; i++)
    {
      ind[3*ii+0] = jj+2; ind[3*ii+1] = jj+0; ind[3*ii+2] = jj+1; ii++;
      ind[3*ii+0] = jj+3; ind[3*ii+1] = jj+2; ind[3*ii+2] = jj+1; ii++;
      jj += 4;
    }

  elementbuffer = OpenGLBufferPtr<unsigned int> (ind);
  
  FontPtr font = getGlGribFontPtr (opts.font);

  label.setup (font, std::string (24, ' '), opts.position.xmin, opts.position.ymax + 0.01, opts.font.bitmap.scale, StringTypes::SW);
  label.setForegroundColor (opts.font.color.foreground);
  label.setBackgroundColor (opts.font.color.background);
  label.setHalo (opts.font.halo.width);

  setReady ();
}

double Mapscale::distPerHeight (const View & view)
{
  // Horizontal step of a few pixels at the centre of the view (the bar is horizontal)
  const float dx = 5.0f;
  float xc, yc, lat1, lon1, lat2, lon2;
  if (view.getScreenCoordsFromLatLon (&xc, &yc, view.getOptions ().lat, view.getOptions ().lon) 
   && view.getLatLonFromScreenCoords (xc - dx, yc, &lat1, &lon1)
   && view.getLatLonFromScreenCoords (xc + dx, yc, &lat2, &lon2))
    {
      // Double precision required here
      auto xyz = [] (double lat, double lon)
      {
        lat = lat * M_PI / 180.0; lon = lon * M_PI / 180.0;
        return glm::dvec3 (std::cos (lat) * std::cos (lon), std::cos (lat) * std::sin (lon), std::sin (lat));
      };
      double c = glm::dot (xyz (lat1, lon1), xyz (lat2, lon2));
      return std::acos (std::min (1.0, std::max (-1.0, c))) * view.getHeight () / (2.0 * dx);
    }
  // Centre of the view off the window
  const double frac0 = 0.25;
  return view.fracToDistAtNadir (frac0) / frac0;
}

void Mapscale::setupVertexAttributes () const
{
  elementbuffer->bind (GL_ELEMENT_ARRAY_BUFFER);
}

void Mapscale::reSize (const View & view) 
{
  if (! isReady ())
    return;

  const double a = 6371229.0;

  // Distance of one window height
  float dist0 = a * distPerHeight (view);

  frac1 = opts.position.xmax - opts.position.xmin;

  float dist1 = dist0 * frac1;

  int ndigits = 0;
  float pow10 = 1;
  while (static_cast<int>(dist1 / pow10))
    {
      ndigits++;
      pow10 = pow10 * 10;
    }
  
  ndigits--;
  pow10 = pow10 / 10;

  dist1 = pow10 * static_cast<int>(dist1 / pow10);
  frac1 = dist1 / dist0;

  std::string str;
  if (dist1 > 1000)
    str = std::to_string (static_cast<int>(dist1/1000)) + " km";
  else
    str = std::to_string (static_cast<int>(dist1)) + " m";

  // Plane projections : the scale is valid at the centre of the view, whose latitude is given
  if (view.isPlane ())
    {
      int lat = static_cast<int> (std::lround (view.getOptions ().lat));
      str = str + " at " + std::to_string (std::abs (lat)) + "°" + (lat > 0 ? "N" : (lat < 0 ? "S" : ""));
    }
  
  if (label_str != str)
    {
      label.update (str);
      label_str = str;
    }

}

void Mapscale::render (const glm::mat4 & MVP) const
{
  if (! isReady ())
    return;

  label.render (MVP);

  Program * program = Program::load ("MAPSCALE");

  program->use ();

  program->set ("MVP", MVP);
  program->set ("xmin", opts.position.xmin);
  program->set ("xmax", opts.position.xmin + frac1);
  program->set ("ymin", opts.position.ymin);
  program->set ("ymax", opts.position.ymax);
  program->set ("color1", opts.color1);
  program->set ("color2", opts.color2);
  
  VAID.bind ();
  glDrawElements (GL_TRIANGLES, 3 * nt, GL_UNSIGNED_INT, nullptr);
  VAID.unbind ();

}

}
