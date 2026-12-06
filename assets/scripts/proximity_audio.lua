-- Example Heron Engine Lua Script for managing an Audio Source
-- Attach an Audio Source component AND this Lua Script component to the same entity.

function OnCreate()
    Log.Info("Audio controller Lua script started")
    Audio.SetSpatial3D(true)
    Audio.SetVolume(1.0)
end

function OnUpdate(dt)
    -- Press E to toggle audio playback on this entity
    if Input.IsKeyPressed("E") then
        if not Audio.IsPlaying() then
            Audio.Play()
        end
    end

    -- Press Q to stop audio playback
    if Input.IsKeyPressed("Q") then
        if Audio.IsPlaying() then
            Audio.Stop()
        end
    end

    -- Proximity volume fade if a "Player" entity exists in the scene
    if Scene.FindEntity("Player") then
        local dist = Scene.DistanceTo("Player")
        if dist >= 0 then
            local vol = math.max(0.0, math.min(1.0, 1.0 - (dist / 30.0)))
            Audio.SetVolume(vol)
        end
    end
end
