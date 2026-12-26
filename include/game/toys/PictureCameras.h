#ifndef GAME_TOYS_PICTURECAMERAS_H
#define GAME_TOYS_PICTURECAMERAS_H

// The camera for the picture of a species. The distances are in thousandths.
struct PictureCamera {
    int size; // Of what the picture shows. 0 when the species has no camera of its own.
    int height;
    int angle; // In degrees
};

extern const PictureCamera gPictureCameras[496]; // By species

#endif
