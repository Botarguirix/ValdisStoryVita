// Unica unidad con la implementacion de stb_image (la usan gfx.cpp y convert.cpp)
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include "../third_party/stb_image.h"
#define STB_TRUETYPE_IMPLEMENTATION   // letras .ttf del usuario (fn_draw.cpp)
#include "../third_party/stb_truetype.h"
