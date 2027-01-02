/****************************************************************************
 * WiiMC
 *
 * pictures.cpp
 * Loads the picture on show and its neighbours in the background
 ***************************************************************************/

#include <stdio.h>
#include <string>

#include "pictures.h"
#include "picdecode.h"
#include "fileop.h"
#include "filebrowser.h"
#include "drivers/Thread.h"

#define MAX_PICTURE_FILE (6*1024*1024)
#define SLOTS 3 // previous, current, next
#define LOADER_STACK (64*1024)

// the decoded pictures, main thread only
static struct Slot
{
    std::string path;
    Picture picture;
} slots[SLOTS];

// shared with the loader
struct Loader
{
    Thread thread;
    ThreadSync sync;
    std::string request; // empty when there is nothing to load
    std::string loaded;  // empty until a result is ready
    GuiImageData::DecodedImage image;
    int angle;
};

static Loader *loader;

static bool quit; // under sync.mutex

static void Load(const char *path, int boxW, int boxH,
    GuiImageData::DecodedImage &out, int *angle)
{
    // stdio, as LoadFile() would cut off a folder that is still being read
    FILE *file = fopen(path, "rb");
    long size = 0;
    uint8_t *data = NULL;

    if(!file)
        return;

    if(fseek(file, 0, SEEK_END) == 0)
        size = ftell(file);

    if(size >= 8 && size <= MAX_PICTURE_FILE && fseek(file, 0, SEEK_SET) == 0)
        data = (uint8_t *)malloc(size);

    if(data && fread(data, 1, size, file) == (size_t)size)
    {
        if(data[0] == 0xFF && data[1] == 0xD8)
        {
            *angle = JpegAngle(data, size);
            out.rgba.reset(DecodeJpegFitted(data, size, *angle, boxW, boxH, &out.width, &out.height));
        }
        else
        {
            out = GuiImageData::decodeToRgba(data, boxW, boxH);
        }
        out.assetScaled = false;
    }
    free(data);
    fclose(file);
}

static void *LoaderThread(void *)
{
    const int boxW = platform->getVideo()->getScreenWidth();
    const int boxH = platform->getVideo()->getScreenHeight();

    loader->sync.mutex.lock();

    while(!quit)
    {
        if(loader->request.empty() || !loader->loaded.empty())
        {
            loader->sync.workCond.wait(loader->sync.mutex);
            continue;
        }

        std::string path = loader->request;
        GuiImageData::DecodedImage image;
        int angle = 0;

        loader->sync.mutex.unlock();
        Load(path.c_str(), boxW, boxH, image, &angle);
        loader->sync.mutex.lock();

        loader->image = std::move(image);
        loader->angle = angle;
        loader->loaded = path;
        loader->request.clear();
    }
    loader->sync.mutex.unlock();
    return NULL;
}

void OpenPictures()
{
    if(loader)
        return;

    quit = false;
    loader = new Loader;
    loader->thread.start(LoaderThread, NULL, LOADER_STACK, ThreadPriority::Low);
}

static void FreeSlot(Slot &slot)
{
    delete slot.picture.image;
    slot.picture.image = NULL;
    slot.path.clear();
}

void ClosePictures()
{
    if(!loader)
        return;

    loader->sync.mutex.lock();
    quit = true;
    loader->sync.workCond.signal();
    loader->sync.mutex.unlock();
    loader->thread.join();
    delete loader;
    loader = NULL;

    for(Slot &slot : slots)
        FreeSlot(slot);
}

static bool IsFile(int index)
{
    return index >= 0 && index < browser.numEntries &&
        browserList[index].type == TYPE_FILE && browserList[index].file;
}

int NextPicture(int index, int dir)
{
    int count = browser.numEntries;

    for(int i = 1; i < count; i++)
    {
        int next = ((index + dir * i) % count + count) % count;

        if(IsFile(next))
            return next;
    }
    return index;
}

static std::string PathOf(int index)
{
    char path[MAXPATHLEN] = {0};

    if(IsFile(index))
        GetFullPath(&browserList[index], path);
    return path;
}

static Slot *FindSlot(const std::string &path)
{
    for(Slot &slot : slots)
        if(!path.empty() && slot.path == path)
            return &slot;
    return NULL;
}

const Picture *UpdatePictures(int index)
{
    if(!loader)
        return NULL;

    // wanted, most urgent first
    const std::string wanted[SLOTS] = {
        PathOf(index),
        IsFile(index) ? PathOf(NextPicture(index, 1)) : "",
        IsFile(index) ? PathOf(NextPicture(index, -1)) : ""
    };

    MutexLock lock(loader->sync.mutex);

    if(!loader->loaded.empty())
    {
        // take it if it is still wanted, over a slot that isn't
        bool want = false;

        for(const std::string &path : wanted)
            want |= path == loader->loaded;

        for(Slot &slot : slots)
        {
            if(!want || FindSlot(loader->loaded))
                break;

            if(slot.path == wanted[0] && !slot.path.empty())
                continue;
            if(slot.path == wanted[1] && !slot.path.empty())
                continue;
            if(slot.path == wanted[2] && !slot.path.empty())
                continue;

            FreeSlot(slot);
            slot.path = loader->loaded;
            slot.picture.angle = loader->angle;

            if(loader->image.valid())
            {
                GuiImageData *image = new GuiImageData;

                if(image->uploadDecoded(std::move(loader->image)))
                    slot.picture.image = image;
                else
                    delete image;
            }
        }
        loader->image = GuiImageData::DecodedImage();
        loader->loaded.clear();
        loader->sync.workCond.signal();
    }

    if(loader->request.empty())
    {
        for(const std::string &path : wanted)
        {
            if(path.empty() || FindSlot(path))
                continue;

            loader->request = path;
            loader->sync.workCond.signal();
            break;
        }
    }

    Slot *slot = FindSlot(wanted[0]);
    return slot ? &slot->picture : NULL;
}
