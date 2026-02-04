#!/bin/zsh

DYLD_LIBRARY_PATH=$(brew --prefix fltk@1.3)/lib:$DYLD_LIBRARY_PATH ./macos-arm/ray-solution