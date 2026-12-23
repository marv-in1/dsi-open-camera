// DSi Open Camera - SD card / DCIM helpers
#ifndef STORAGE_H
#define STORAGE_H

#include "app.h"

// Init FAT and create /DCIM/100DSI00. Returns true if SD is usable.
bool storageInit(void);
bool storageOk(void);

// Next free file number for a given prefix (e.g. "IMG_" -> 1-based counter)
int storageNextNumber(const char *prefix);

// Build a full path like /DCIM/100DSI00/IMG_0007.JPG
void storagePhotoPath(char *out, int size, int num);
void storageVideoPath(char *out, int size, int num);
// Thumbnail path for a photo file name (e.g. IMG_0001.JPG -> /DCIM/thumbs/IMG_0001.JPG)
void storageThumbPath(char *out, int size, const char *photoName);
#define THUMB_DIR "/DCIM/thumbs"
#define THUMB_W 128
#define THUMB_H 96

// Collect sorted list of photo (.JPG) files in the DCIM folder.
// Returns count; fills names[] with file names (caller provides array of char[64]).
int storageListPhotos(char names[][64], int maxCount);

#endif // STORAGE_H
