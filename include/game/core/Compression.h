#ifndef GAME_CORE_COMPRESSION_H
#define GAME_CORE_COMPRESSION_H

#include "types.h"
#include <memory>

// The result is in MEM2, ready for the graphics processor
std::tr1::shared_ptr<u8> DecompressLZ(const void* source);
std::tr1::shared_ptr<u8> DecompressHuffman(const void* source);

#endif
