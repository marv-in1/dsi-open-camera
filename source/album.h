// DSi Open Camera - album (photo gallery): grid overview, full view, delete
#ifndef ALBUM_H
#define ALBUM_H

#include "app.h"

void albumEnter(void);            // (re)load the photo list
void albumDraw(void);             // draw current state; call every frame
void albumTouch(touchPosition *t); // handle a touch press
void albumLeave(void);

#endif // ALBUM_H
