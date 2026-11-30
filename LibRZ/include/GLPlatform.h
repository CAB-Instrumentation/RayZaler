//
//  Copyright (c) 2026 Centro de Astrobiología (CSIC-INTA)
//
//  This program is free software: you can redistribute it and/or modify
//  it under the terms of the GNU Lesser General Public License as
//  published by the Free Software Foundation, either version 3 of the
//  License, or (at your option) any later version.
//
//  This program is distributed in the hope that it will be useful, but
//  WITHOUT ANY WARRANTY; without even the implied warranty of
//  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//  GNU Lesser General Public License for more details.
//
//  You should have received a copy of the GNU Lesser General Public
//  License along with this program.  If not, see
//  <http://www.gnu.org/licenses/>
//

//
// Portable OpenGL / GLU includes. Include this header instead of
// <GL/gl.h>, <GL/glu.h> or <GL/glut.h>: GLUT is only needed by RZViewer.
//

#ifndef _GL_PLATFORM_H
#define _GL_PLATFORM_H

#if defined(__APPLE__)
#  ifndef GL_SILENCE_DEPRECATION
#    define GL_SILENCE_DEPRECATION
#  endif
#  include <OpenGL/gl.h>
#  include <OpenGL/glu.h>
#else
#  if defined(_WIN32)
#    ifndef WIN32_LEAN_AND_MEAN
#      define WIN32_LEAN_AND_MEAN
#    endif
#    ifndef NOMINMAX
#      define NOMINMAX
#    endif
#    include <windows.h>
#  endif
#  include <GL/gl.h>
#  include <GL/glu.h>
#endif

#endif // _GL_PLATFORM_H
