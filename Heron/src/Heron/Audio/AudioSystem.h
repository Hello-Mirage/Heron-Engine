#pragma once

#include <string>
#include <unordered_map>
#include <cstdint>

#include "miniaudio.h"

namespace Heron {

    class AudioSystem {
    public:
        static void Init();
        static void Shutdown();

        static void PlayTrack(uint32_t entityId, const std::string& filepath,
                              float volume = 1.0f, float pitch = 1.0f,
                              bool spatial3D = true, float minDist = 2.0f, float maxDist = 40.0f);

        static void SetVolume(uint32_t entityId, float volume);
        static void SetPitch(uint32_t entityId, float pitch);
        static void SetSpatialization(uint32_t entityId, bool enabled, float minDist = 2.0f, float maxDist = 40.0f);
        static void SetSoundPosition(uint32_t entityId, float x, float y, float z);

        static void SetListenerTransform(float x, float y, float z,
                                         float fwdX, float fwdY, float fwdZ,
                                         float upX, float upY, float upZ);

        static bool IsPlaying(uint32_t entityId);
        static bool IsTrackFinished(uint32_t entityId);
        static void StopTrack(uint32_t entityId);

    private:
        static ma_engine* s_Engine;
        static std::unordered_map<uint32_t, ma_sound*> s_Sounds;
    };

} // namespace Heron
