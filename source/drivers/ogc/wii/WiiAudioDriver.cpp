/****************************************************************************
 * Platform Abstraction Layer
 * Daryl Borth 2009-2026
 * WiiAudioDriver.cpp
 ***************************************************************************/
#include <ogc/dsp.h>
#include <ogcsys.h>
#include <unistd.h>

#include "WiiAudioDriver.h"
#include "../OgcMediaAudio.h"

static WiiAudioDriver *instance = nullptr;

void WiiAudioDriver::init() {
	instance = this;
	AUDIO_Init(NULL);
	DSP_Init();
	AUDIO_StopDMA();
	AUDIO_SetDSPSampleRate(AI_SAMPLERATE_32KHZ);
	streamVolume = 127;
	mediaAudio = new OgcMediaAudio();
	mediaAudio->init();
}

void WiiAudioDriver::startMediaAudio() {
	mediaAudio->startAudio();
}

void WiiAudioDriver::stopMediaAudio() {
	mediaAudio->stopAudio();
}

void WiiAudioDriver::startMenuAudio() {

}

void WiiAudioDriver::stopMenuAudio() {

}

void WiiAudioDriver::shutdown() {
	instance = nullptr;
}

WiiAudioDriver::~WiiAudioDriver() {
	delete mediaAudio;
}
