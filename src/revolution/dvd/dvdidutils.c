#include "revolution/dvd.h"
#include "string.h"

#define ANY_NUMBER 0xFF

// An empty game name and a disk number or version of 0xFF match anything
BOOL DVDCompareDiskID(const DVDDiskID* lhs, const DVDDiskID* rhs) {
    if (lhs->gameName[0] && rhs->gameName[0] && strncmp(&lhs->gameName[0], &rhs->gameName[0], 4)) {
        return FALSE;
    }
    if (!lhs->company[0] || !rhs->company[0] || strncmp(&lhs->company[0], &rhs->company[0], 2)) {
        return FALSE;
    }
    if (lhs->diskNumber != ANY_NUMBER && rhs->diskNumber != ANY_NUMBER && lhs->diskNumber != rhs->diskNumber) {
        return FALSE;
    }
    if (lhs->gameVersion != ANY_NUMBER && rhs->gameVersion != ANY_NUMBER && lhs->gameVersion != rhs->gameVersion) {
        return FALSE;
    }
    return TRUE;
}
