#!/bin/bash


export GLGRIB_PREFIX=../..

perl -Mblib=../perl5/glfw -Mblib bin/glgrib-tk $*
