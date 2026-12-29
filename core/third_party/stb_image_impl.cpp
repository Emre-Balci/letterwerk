// The implementation of stb_image (external/stb, public domain or MIT), compiled in its own target letter-stb
// whose warnings are off: it is third-party C, not held to letterwerk's rules. letter-core calls it only through
// core/src/codec/stb.cpp. Only what letterwerk needs is built: decoding from memory, PNG, JPEG and GIF.
#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_GIF
// STBI_MAX_DIMENSIONS keeps stb_image's default (2^24): decode_stb() checks the size from stbi_info_from_memory()
// against kMaxImageSide itself, so that a picture that is too large gives kResourceLimit, not a decoding error.
#include "stb_image.h"
