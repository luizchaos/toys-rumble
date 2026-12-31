#include "game/io/DCIM.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "game/io/SdCard.h"

namespace {

const int FIRST_FOLDER = 100;
const int LAST_FOLDER = 999;
const int LAST_FILE = 9999;

const int ERROR_NOT_FOUND = 2;

const int ATTRIBUTE_NOT_USABLE = 0x0F; // Read only, hidden, system or volume
const int ATTRIBUTE_FOLDER = 0x10;
const int ATTRIBUTE_ALL = 0x7F;

// Without `length` (-1), the name goes to its end
bool ParseFolderName(const char* name, int length, int* number) {
    if (length < 0) {
        length = strlen(name);
    }
    if (length != 8) {
        return false;
    }

    int value = 0;
    for (int i = 0; i < 3; ++i) {
        int c = name[i];
        if (!isdigit(c)) {
            return false;
        }
        value = value * 10 + c - '0';
    }
    for (int i = 3; i < 8; ++i) {
        int c = name[i];
        if (!isalnum(c) && c != '_') {
            return false;
        }
    }
    if (value < FIRST_FOLDER) {
        return false;
    }
    if (number) {
        *number = value;
    }
    return true;
}

bool ParseFileName(const char* name, int length, int* number) {
    if (length < 0) {
        length = strlen(name);
    }
    if (length < 8 || (length > 8 && name[8] != '.')) {
        return false;
    }

    for (int i = 0; i < 4; ++i) {
        int c = name[i];
        if (!isalnum(c) && c != '_') {
            return false;
        }
    }
    int value = 0;
    for (int i = 4; i < 8; ++i) {
        int c = name[i];
        if (!isdigit(c)) {
            return false;
        }
        value = value * 10 + c - '0';
    }
    if (value < 1) {
        return false;
    }
    if (number) {
        *number = value;
    }
    return true;
}

} // namespace

PhotoPlaceResult FindPhotoPlace(int* folder, int* file, bool isNewFolder) {
    if (FAChdir("/DCIM") < 0) {
        if (FAErrnum() == ERROR_NOT_FOUND) {
            *folder = FIRST_FOLDER;
            *file = 1;
            return PHOTO_PLACE_NO_ROOT;
        }
        return PHOTO_PLACE_ERROR;
    }

    FADta entry;
    int lastFolder = FIRST_FOLDER - 1;
    int lastOwnFolder = FIRST_FOLDER - 1; // Of this console
    bool isNumberShared = false;

    int result = SdCard::FindFirst("*", ATTRIBUTE_FOLDER, &entry);
    if (result != 0 && FAErrnum() != ERROR_NOT_FOUND) {
        return PHOTO_PLACE_ERROR;
    }
    while (result == 0) {
        int number;
        if (ParseFolderName(entry.shortName, -1, &number)) {
            if (lastFolder < number) {
                lastFolder = number;
            }
            if (lastOwnFolder < number && !(entry.attribute & ATTRIBUTE_NOT_USABLE) &&
                strncasecmp(&entry.shortName[3], "NIN01", 5) == 0) {
                lastOwnFolder = number;
            }
        }
        result = SdCard::FindNext(&entry);
        if (result != 0 && FAErrnum() != ERROR_NOT_FOUND) {
            return PHOTO_PLACE_ERROR;
        }
    }

    // Two folders with the same number are not valid
    result = SdCard::FindFirst("*", ATTRIBUTE_FOLDER, &entry);
    if (result != 0 && FAErrnum() != ERROR_NOT_FOUND) {
        return PHOTO_PLACE_ERROR;
    }
    while (result == 0) {
        int number;
        if (ParseFolderName(entry.shortName, -1, &number) && number == lastOwnFolder &&
            strncasecmp(&entry.shortName[3], "NIN01", 5) != 0) {
            isNumberShared = true;
        }
        result = SdCard::FindNext(&entry);
        if (result != 0 && FAErrnum() != ERROR_NOT_FOUND) {
            return PHOTO_PLACE_ERROR;
        }
    }

    if (!isNewFolder && lastOwnFolder >= FIRST_FOLDER && !isNumberShared) {
        char name[32];
        snprintf(name, sizeof(name), "%03dNIN01", lastOwnFolder);
        if (FAChdir(name) < 0) {
            return PHOTO_PLACE_ERROR;
        }

        FADta photo;
        int lastFile = 0;
        result = SdCard::FindFirst("*", ATTRIBUTE_ALL, &photo);
        if (result != 0 && FAErrnum() != ERROR_NOT_FOUND) {
            return PHOTO_PLACE_ERROR;
        }
        while (result == 0) {
            int number;
            if (!(photo.attribute & ATTRIBUTE_FOLDER) && ParseFileName(photo.shortName, -1, &number) &&
                lastFile < number) {
                lastFile = number;
                if (number == LAST_FILE) {
                    break;
                }
            }
            result = SdCard::FindNext(&photo);
            if (result != 0 && FAErrnum() != ERROR_NOT_FOUND) {
                return PHOTO_PLACE_ERROR;
            }
        }
        if (lastFile < LAST_FILE) {
            *folder = lastOwnFolder;
            *file = lastFile + 1;
            return PHOTO_PLACE_FOUND;
        }
    }

    if (lastFolder == LAST_FOLDER) {
        *file = -1;
        *folder = -1;
        return PHOTO_PLACE_FULL;
    }
    *folder = lastFolder + 1;
    *file = 1;
    return PHOTO_PLACE_NEW_FOLDER;
}
