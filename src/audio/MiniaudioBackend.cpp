//
// Created by PC on 08/09/2025.
//
#define MINIAUDIO_IMPLEMENTATION
// stb_vorbis initializes mid on the first successful seek probe before the
// second probe reads it. MSVC loses that dependency during link-time
// optimization.
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4701)
#endif
#include "MiniaudioBackend.h"
#ifdef _MSC_VER
#pragma warning(pop)
#endif