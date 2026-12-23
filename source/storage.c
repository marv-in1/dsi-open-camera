// DSi Open Camera - SD card / DCIM helpers
#include "storage.h"
#include <strings.h>

static bool g_fatOk = false;

bool storageInit(void)
{
    g_fatOk = fatInitDefault();
    if (!g_fatOk) return false;
    mkdir(DCIM_DIR, 0777);
    mkdir(PHOTO_DIR, 0777);
    mkdir(THUMB_DIR, 0777);
    return true;
}

bool storageOk(void) { return g_fatOk; }

int storageNextNumber(const char *prefix)
{
    int highest = 0;
    DIR *d = opendir(PHOTO_DIR);
    if (!d) return 1;
    int plen = (int)strlen(prefix);
    while (true) {
        struct dirent *e = readdir(d);
        if (!e) break;
        if (strncmp(e->d_name, prefix, plen) == 0) {
            int v = atoi(e->d_name + plen);
            if (v > highest) highest = v;
        }
    }
    closedir(d);
    return highest + 1;
}

void storagePhotoPath(char *out, int size, int num)
{
    snprintf(out, size, PHOTO_DIR "/IMG_%04d.JPG", num);
}

void storageVideoPath(char *out, int size, int num)
{
    snprintf(out, size, PHOTO_DIR "/MVI_%04d.AVI", num);
}

void storageThumbPath(char *out, int size, const char *photoName)
{
    snprintf(out, size, THUMB_DIR "/%s", photoName);
}

static int cmpStr(const void *a, const void *b)
{
    return strcmp((const char *)a, (const char *)b);
}

int storageListPhotos(char names[][64], int maxCount)
{
    int count = 0;
    DIR *d = opendir(PHOTO_DIR);
    if (!d) return 0;
    while (count < maxCount) {
        struct dirent *e = readdir(d);
        if (!e) break;
        int l = (int)strlen(e->d_name);
        if (l > 4 && strcasecmp(e->d_name + l - 4, ".JPG") == 0) {
            strncpy(names[count], e->d_name, 63);
            names[count][63] = 0;
            count++;
        }
    }
    closedir(d);
    qsort(names, count, 64, cmpStr);
    return count;
}
