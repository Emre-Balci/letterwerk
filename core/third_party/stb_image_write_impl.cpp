// The implementation of stb_image_write (external/stb, public domain or MIT), compiled in its own target
// letter-stb-write whose warnings are off: it is third-party C, not held to letterwerk's rules. letter-core
// calls it only through core/src/codec/png.cpp (PNG export); the tests also encode PNG and JPEG pictures in
// memory with stbi_write_png_to_func() and stbi_write_jpg_to_func().
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#include "stb_image_write.h"
