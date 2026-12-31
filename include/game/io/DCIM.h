#ifndef GAME_IO_DCIM_H
#define GAME_IO_DCIM_H

// The folders and files with the photos of an SD card. They have the names of the cameras' standard: DCIM/100NIN01 for
// a folder, and four characters and four digits for a file.

enum PhotoPlaceResult {
    PHOTO_PLACE_FULL = 0,       // There are no more numbers
    PHOTO_PLACE_NO_ROOT = 1,    // The card does not have the folder DCIM
    PHOTO_PLACE_NEW_FOLDER = 2, // The folder of the photo does not exist yet
    PHOTO_PLACE_FOUND = 3,
    PHOTO_PLACE_ERROR = 4,
};

// The numbers for the next photo. Only for a fiber.
PhotoPlaceResult FindPhotoPlace(int* folder, int* file, bool isNewFolder);

#endif
