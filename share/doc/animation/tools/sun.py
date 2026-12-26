#!/usr/bin/env python3
# Sub-solar point: glgrib formula (Scene::updateLight) against the NOAA solar
# position equations (general solar position, NOAA Global Monitoring Division).
# Usage : sun.py [table|year]
import math
import sys
from datetime import datetime, timedelta

NDAY = [31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31]

def glgrib (d):
    # Copy of Scene::updateLight
    dtrop = 23.0 + 26.0 / 60.0
    eday = 31 + 28 + 20
    cday = d.day - 1 + sum (NDAY[:d.month - 1])
    time = (d.hour * 60.0 + d.minute) * 60.0 + d.second
    lat = dtrop * math.sin (2 * math.pi * (cday - eday) / 365.0)
    lon = 360.0 * ((12.0 * 3600.0 - time) / (24.0 * 3600.0))
    return lon, lat

def noaa (d):
    # Fractional year (radians), equation of time (minutes), declination (radians)
    leap = (d.year % 4 == 0) and ((d.year % 100 != 0) or (d.year % 400 == 0))
    ndays = 366 if leap else 365
    doy = d.timetuple ().tm_yday
    g = 2 * math.pi / ndays * (doy - 1 + (d.hour - 12) / 24.0 + d.minute / 1440.0)
    eqtime = 229.18 * (0.000075 + 0.001868 * math.cos (g) - 0.032077 * math.sin (g)
                       - 0.014615 * math.cos (2 * g) - 0.040849 * math.sin (2 * g))
    decl = (0.006918 - 0.399912 * math.cos (g) + 0.070257 * math.sin (g)
            - 0.006758 * math.cos (2 * g) + 0.000907 * math.sin (2 * g)
            - 0.002697 * math.cos (3 * g) + 0.00148 * math.sin (3 * g))
    utmin = d.hour * 60.0 + d.minute + d.second / 60.0
    # The sun is overhead where the true solar time is 12:00
    lon = (720.0 - utmin - eqtime) / 4.0
    return lon, math.degrees (decl)

def wrap (x):
    return (x + 180.0) % 360.0 - 180.0

def main ():
    mode = sys.argv[1] if len (sys.argv) > 1 else 'table'

    if mode == 'table':
        dates = ['2024-01-01 00:00', '2024-02-11 12:00', '2024-03-20 03:06', '2024-05-14 12:00',
                 '2024-06-20 20:51', '2024-09-22 12:44', '2024-11-03 12:00', '2024-12-21 09:20',
                 '2024-12-31 18:00', '2019-07-10 01:00', '2019-07-11 12:00']
        print ('%-17s %9s %8s %9s %8s %7s %7s' % ('date (UTC)', 'lon gl', 'lat gl', 'lon noaa', 'lat noaa', 'dlon', 'dlat'))
        for s in dates:
            d = datetime.strptime (s, '%Y-%m-%d %H:%M')
            lg, ag = glgrib (d)
            ln, an = noaa (d)
            print ('%-17s %9.3f %8.3f %9.3f %8.3f %7.3f %7.3f' % (s, wrap (lg), ag, wrap (ln), an, wrap (lg - ln), ag - an))
    else:
        # Largest errors over one year, every 6 hours
        year = int (mode) if mode.isdigit () else 2025
        d = datetime (year, 1, 1)
        worst_lon = (0, None)
        worst_lat = (0, None)
        while d.year == year:
            lg, ag = glgrib (d)
            ln, an = noaa (d)
            dlon, dlat = wrap (lg - ln), ag - an
            if abs (dlon) > abs (worst_lon[0]):
                worst_lon = (dlon, d)
            if abs (dlat) > abs (worst_lat[0]):
                worst_lat = (dlat, d)
            d += timedelta (hours = 6)
        print ('%d: largest longitude error %.2f deg on %s' % (year, worst_lon[0], worst_lon[1]))
        print ('%d: largest latitude  error %.2f deg on %s' % (year, worst_lat[0], worst_lat[1]))

if __name__ == '__main__':
    main ()
