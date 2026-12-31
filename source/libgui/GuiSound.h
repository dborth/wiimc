/****************************************************************************
 * libgui
 *
 * Tantric 2009-2012
 *
 * GuiSound.h
 ***************************************************************************/

#pragma once

enum
{
    SOUND_PCM,
    SOUND_OGG
};

//!Sound conversion and playback. A wrapper for other sound libraries - ASND, libmad, ltremor, etc
class GuiSound
{
    public:
        //!Constructor
        //!\param s Pointer to the sound data
        //!\param l Length of sound data
        //!\param t Sound format type (SOUND_PCM or SOUND_OGG)
        GuiSound(const u8 * s, s32 l, int t);
        //!Destructor
        ~GuiSound();

        //!Operator overload: new, delete, new[] and delete[]
        void *operator new(size_t size);
        void operator delete(void *p);
        void *operator new[](size_t size);
        void operator delete[](void *p);

        //!Start sound playback
        void Play();
        //!Stop sound playback
        void Stop();
        //!Pause sound playback
        void Pause();
        //!Resume sound playback
        void Resume();
        //!Checks if the sound is currently playing
        //!\return true if sound is playing, false otherwise
        bool IsPlaying();
        //!Set sound volume
        //!\param v Sound volume (0-100)
        void SetVolume(int v);
        //!Set the sound to loop playback (only applies to OGG)
        //!\param l Loop (true to loop)
        void SetLoop(bool l);
    protected:
        const u8 * sound; //!< Pointer to the sound data
        int type; //!< Sound format type (SOUND_PCM or SOUND_OGG)
        s32 length; //!< Length of sound data
        s32 voice; //!< Currently assigned ASND voice channel
        s32 volume; //!< Sound volume (0-100)
        bool loop; //!< Loop sound playback
};
