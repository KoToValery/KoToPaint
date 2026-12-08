/*
 * stb_impl.c — компилационна единица с имплементацията на stb.
 * Компилира се веднъж като отделна статична библиотека (виж CMakeLists.txt),
 * за да не се дублира кодът в отделните .cpp файлове.
 */
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
