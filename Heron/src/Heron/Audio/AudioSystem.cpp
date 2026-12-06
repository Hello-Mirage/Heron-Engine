#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"

#include "AudioSystem.h"
#include "Heron/Core/Log.h"

#include <algorithm>

namespace Heron {

    ma_engine*                              AudioSystem::s_Engine = nullptr;
    std::unordered_map<uint32_t, ma_sound*> AudioSystem::s_Sounds;

    void AudioSystem::Init() {
        s_Engine = new ma_engine();
        ma_result result = ma_engine_init(nullptr, s_Engine);
        if (result != MA_SUCCESS) {
            HRN_CORE_ERROR("AudioSystem: Failed to initialize miniaudio engine! Code: {0}", (int)result);
            delete s_Engine;
            s_Engine = nullptr;
        } else {
            HRN_CORE_INFO("AudioSystem: Initialized successfully.");
        }
    }

    void AudioSystem::Shutdown() {
        for (auto& [id, sound] : s_Sounds) {
            if (sound) {
                ma_sound_stop(sound);
                ma_sound_uninit(sound);
                delete sound;
            }
        }
        s_Sounds.clear();

        if (s_Engine) {
            ma_engine_uninit(s_Engine);
            delete s_Engine;
            s_Engine = nullptr;
        }
        HRN_CORE_INFO("AudioSystem: Shut down.");
    }

    void AudioSystem::PlayTrack(uint32_t entityId, const std::string& filepath,
                                float volume, float pitch, bool spatial3D, float minDist, float maxDist) {
        if (!s_Engine || filepath.empty()) return;

        StopTrack(entityId);

        ma_sound* sound = new ma_sound();
        ma_result result = ma_sound_init_from_file(s_Engine, filepath.c_str(), 0, nullptr, nullptr, sound);
        if (result != MA_SUCCESS) {
            HRN_CORE_ERROR("AudioSystem: Failed to load '{0}'. Code: {1}", filepath, (int)result);
            delete sound;
            return;
        }

        ma_sound_set_volume(sound, std::clamp(volume, 0.0f, 4.0f));
        ma_sound_set_pitch(sound, std::clamp(pitch, 0.1f, 4.0f));
        ma_sound_set_spatialization_enabled(sound, spatial3D ? MA_TRUE : MA_FALSE);
        ma_sound_set_min_distance(sound, std::max(0.1f, minDist));
        ma_sound_set_max_distance(sound, std::max(minDist + 0.5f, maxDist));
        ma_sound_set_attenuation_model(sound, ma_attenuation_model_inverse);

        ma_sound_start(sound);
        s_Sounds[entityId] = sound;
        HRN_CORE_INFO("AudioSystem: Playing '{0}' for entity {1}", filepath, entityId);
    }

    void AudioSystem::SetVolume(uint32_t entityId, float volume) {
        auto it = s_Sounds.find(entityId);
        if (it != s_Sounds.end() && it->second) {
            ma_sound_set_volume(it->second, std::clamp(volume, 0.0f, 4.0f));
        }
    }

    void AudioSystem::SetPitch(uint32_t entityId, float pitch) {
        auto it = s_Sounds.find(entityId);
        if (it != s_Sounds.end() && it->second) {
            ma_sound_set_pitch(it->second, std::clamp(pitch, 0.1f, 4.0f));
        }
    }

    void AudioSystem::SetSpatialization(uint32_t entityId, bool enabled, float minDist, float maxDist) {
        auto it = s_Sounds.find(entityId);
        if (it != s_Sounds.end() && it->second) {
            ma_sound_set_spatialization_enabled(it->second, enabled ? MA_TRUE : MA_FALSE);
            ma_sound_set_min_distance(it->second, std::max(0.1f, minDist));
            ma_sound_set_max_distance(it->second, std::max(minDist + 0.5f, maxDist));
        }
    }

    void AudioSystem::SetSoundPosition(uint32_t entityId, float x, float y, float z) {
        auto it = s_Sounds.find(entityId);
        if (it != s_Sounds.end() && it->second) {
            ma_sound_set_position(it->second, x, y, z);
        }
    }

    void AudioSystem::SetListenerTransform(float x, float y, float z,
                                           float fwdX, float fwdY, float fwdZ,
                                           float upX, float upY, float upZ) {
        if (!s_Engine) return;
        ma_engine_listener_set_position(s_Engine, 0, x, y, z);
        ma_engine_listener_set_direction(s_Engine, 0, fwdX, fwdY, fwdZ);
        ma_engine_listener_set_world_up(s_Engine, 0, upX, upY, upZ);
    }

    bool AudioSystem::IsPlaying(uint32_t entityId) {
        auto it = s_Sounds.find(entityId);
        if (it == s_Sounds.end() || !it->second) return false;
        return ma_sound_is_playing(it->second) == MA_TRUE;
    }

    bool AudioSystem::IsTrackFinished(uint32_t entityId) {
        auto it = s_Sounds.find(entityId);
        if (it == s_Sounds.end() || !it->second) return true;
        return ma_sound_at_end(it->second) == MA_TRUE;
    }

    void AudioSystem::StopTrack(uint32_t entityId) {
        auto it = s_Sounds.find(entityId);
        if (it != s_Sounds.end() && it->second) {
            ma_sound_stop(it->second);
            ma_sound_uninit(it->second);
            delete it->second;
            s_Sounds.erase(it);
        }
    }

} // namespace Heron
