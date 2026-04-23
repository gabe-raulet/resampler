#!/bin/bash

clang `pkg-config --cflags --libs portaudio-2.0 sndfile` -O2 -o resampler resampler.c
