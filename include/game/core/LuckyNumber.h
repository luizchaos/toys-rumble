#ifndef GAME_CORE_LUCKYNUMBER_H
#define GAME_CORE_LUCKYNUMBER_H

#include "types.h"

// The numbers of the passwords have 16 digits, in 4 parts of 4 digits each

extern const u8 gLuckyNumberTable[100];

// Hides the number, so that similar numbers do not look similar
void ScrambleLuckyNumber(u16* parts);

// The last part of the number, to find errors in the others
u16 CalculateLuckyNumberCheck(const u16* parts, const u8* table);

#endif
