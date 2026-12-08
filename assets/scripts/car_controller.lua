-- Heron Off-Road Rally Car Controller

local startX, startY, startZ = 54.0, 4.5, 0.0
local yawDeg = 0.0
local pitchDeg = 0.0
local rollDeg = 0.0

local nitro = 1.0
local boostTimer = 0.0
local padBoostCooldown = 0.0

local nextCheckpoint = 1
local totalCheckpoints = 8
local lap = 1
local maxLaps = 3
local score = 0
local raceTime = 0.0
local lapTime = 0.0
local bestLap = nil
local finished = false

local lastSafeX, lastSafeY, lastSafeZ, lastSafeYaw = 54.0, 4.5, 0.0, 0.0
local bannerText = "DRIVE COUNTER-CLOCKWISE THROUGH GATE 1"
local bannerTimer = 4.0

local function clamp(x, lo, hi)
    if x < lo then return lo end
    if x > hi then return hi end
    return x
end

local function lerp(a, b, t)
    return a + (b - a) * clamp(t, 0.0, 1.0)
end

local function fmtTime(sec)
    local m = math.floor(sec / 60.0)
    local s = sec - m * 60.0
    return string.format("%02d:%05.2f", m, s)
end

local function resetToCheckpoint()
    Physics.SetPosition(lastSafeX, lastSafeY + 1.2, lastSafeZ)
    Physics.SetVelocity(0.0, 0.0, 0.0)
    yawDeg = lastSafeYaw
    pitchDeg = 0.0
    rollDeg = 0.0
    Transform.SetRotation(0.0, yawDeg, 0.0)
end

local function restartRace()
    lastSafeX, lastSafeY, lastSafeZ, lastSafeYaw = startX, startY, startZ, 0.0
    resetToCheckpoint()
    nextCheckpoint = 1
    lap = 1
    score = 0
    raceTime = 0.0
    lapTime = 0.0
    nitro = 1.0
    boostTimer = 0.0
    finished = false
    bannerText = "GO! HIT CHECKPOINT 1"
    bannerTimer = 3.0
end

function OnCreate()
    local x, y, z = Transform.GetPosition()
    startX, startY, startZ = x, y, z
    lastSafeX, lastSafeY, lastSafeZ, lastSafeYaw = x, y, z, 0.0
    if Save.HasKey("rally_best_lap") then
        bestLap = Save.Get("rally_best_lap", 999.0)
    end
    Particles.SetRate(10.0, "ExhaustFX")
end

function OnTriggerEnter(otherName, otherId)
    if finished then return end

    if string.sub(otherName, 1, 9) == "BoostPad_" and padBoostCooldown <= 0.0 then
        padBoostCooldown = 0.75
        boostTimer = 1.35
        nitro = clamp(nitro + 0.35, 0.0, 1.0)
        score = score + 75
        Audio.PlayOn("BoostAudio", 1)
        Particles.Burst(35, "ExhaustFX")
        bannerText = "TURBO BOOST! +75"
        bannerTimer = 1.6
        return
    end

    local expected = "Checkpoint_" .. tostring(nextCheckpoint)
    if otherName == expected then
        Audio.PlayOn("CheckpointAudio", 1)
        score = score + 150
        nitro = clamp(nitro + 0.25, 0.0, 1.0)
        Particles.Burst(24, "ExhaustFX")

        local cx, cy, cz = Transform.GetPosition()
        lastSafeX, lastSafeY, lastSafeZ, lastSafeYaw = cx, cy, cz, yawDeg

        if nextCheckpoint == totalCheckpoints then
            if bestLap == nil or lapTime < bestLap then
                bestLap = lapTime
                Save.Set("rally_best_lap", bestLap)
            end
            if lap >= maxLaps then
                finished = true
                score = score + 500
                if score > Save.Get("rally_best_score", 0) then
                    Save.Set("rally_best_score", score)
                end
                bannerText = "RACE COMPLETE! FINAL SCORE: " .. tostring(score)
                bannerTimer = 10.0
                Particles.Burst(60, "ExhaustFX")
            else
                lap = lap + 1
                nextCheckpoint = 1
                lapTime = 0.0
                bannerText = "LAP " .. tostring(lap) .. " / " .. tostring(maxLaps) .. "!"
                bannerTimer = 2.5
            end
        else
            nextCheckpoint = nextCheckpoint + 1
            bannerText = "CHECKPOINT CLEARED! +150"
            bannerTimer = 1.4
        end
    end
end

function OnUpdate(dt)
    if dt <= 0.0 then return end
    if dt > 0.05 then dt = 0.05 end

    if bannerTimer > 0.0 then bannerTimer = bannerTimer - dt end
    if padBoostCooldown > 0.0 then padBoostCooldown = padBoostCooldown - dt end
    if boostTimer > 0.0 then boostTimer = boostTimer - dt end

    if not finished then
        raceTime = raceTime + dt
        lapTime = lapTime + dt
    end

    if Input.IsKeyPressed("R") then
        resetToCheckpoint()
    end

    local throttle = 0.0
    if not finished then
        if Input.IsKeyPressed("W") or Input.IsKeyPressed("Up") then throttle = throttle + 1.0 end
        if Input.IsKeyPressed("S") or Input.IsKeyPressed("Down") then throttle = throttle - 1.0 end
    end

    local steer = 0.0
    if not finished then
        if Input.IsKeyPressed("A") or Input.IsKeyPressed("Left") then steer = steer + 1.0 end
        if Input.IsKeyPressed("D") or Input.IsKeyPressed("Right") then steer = steer - 1.0 end
    end

    local boosting = (not finished) and ((Input.IsKeyPressed("Space") or Input.IsKeyPressed("LeftShift")) and nitro > 0.04)
    if boostTimer > 0.0 then boosting = true end

    if boosting and not (boostTimer > 0.0) then
        nitro = clamp(nitro - dt * 0.42, 0.0, 1.0)
    else
        nitro = clamp(nitro + dt * 0.14, 0.0, 1.0)
    end

    local x, y, z = Transform.GetPosition()
    local vx, vy, vz = Physics.GetVelocity()

    -- Grounded check from car center (inside own sphere so initial overlap is ignored)
    local hitCenter, hitCenterName, _, _, _, _, _, _, distCenter = Physics.Raycast(x, y, z, 0.0, -1.0, 0.0, 2.5)
    local grounded = hitCenter and (hitCenterName ~= "PlayerCar") and (distCenter < 1.25)

    local yawRad = math.rad(yawDeg)
    local fwdX = -math.sin(yawRad)
    local fwdZ = -math.cos(yawRad)
    local rightX = math.cos(yawRad)
    local rightZ = -math.sin(yawRad)

    local fwdSpeed = vx * fwdX + vz * fwdZ
    local latSpeed = vx * rightX + vz * rightZ

    -- Steering proportional to speed
    local speedFactor = clamp(math.abs(fwdSpeed) / 7.0, 0.0, 1.0)
    local dirSign = (fwdSpeed >= -0.5) and 1.0 or -1.0
    if math.abs(throttle) > 0.01 and speedFactor < 0.35 then
        speedFactor = 0.35
    end
    yawDeg = yawDeg + steer * 105.0 * speedFactor * dirSign * dt

    -- Recompute basis after yaw update
    yawRad = math.rad(yawDeg)
    fwdX = -math.sin(yawRad)
    fwdZ = -math.cos(yawRad)
    rightX = math.cos(yawRad)
    rightZ = -math.sin(yawRad)

    -- Acceleration & drag
    local maxSpeed = boosting and 39.0 or 27.0
    local accel = boosting and 36.0 or 22.0
    if grounded then
        if throttle > 0.0 then
            fwdSpeed = fwdSpeed + throttle * accel * dt
        elseif throttle < 0.0 then
            if fwdSpeed > 1.5 then
                fwdSpeed = fwdSpeed - 34.0 * dt
            else
                fwdSpeed = fwdSpeed + throttle * 16.0 * dt
            end
        else
            -- Natural rolling resistance
            fwdSpeed = fwdSpeed * math.exp(-1.8 * dt)
        end

        if boostTimer > 0.0 and fwdSpeed < 34.0 then
            fwdSpeed = lerp(fwdSpeed, 35.0, dt * 6.0)
        end
        fwdSpeed = clamp(fwdSpeed, -13.0, maxSpeed)
        -- Strong lateral tire grip with slight rally drift
        latSpeed = latSpeed * math.exp(-7.5 * dt)
    else
        fwdSpeed = clamp(fwdSpeed, -14.0, 42.0)
        latSpeed = latSpeed * math.exp(-0.8 * dt)
    end

    local newVx = fwdX * fwdSpeed + rightX * latSpeed
    local newVz = fwdZ * fwdSpeed + rightZ * latSpeed
    Physics.SetVelocity(newVx, vy, newVz)

    -- 4-wheel raycast terrain alignment
    local targetPitch = 0.0
    local targetRoll = -steer * clamp(math.abs(fwdSpeed) / 25.0, 0.0, 1.0) * 5.0
    if grounded then
        local hf, nF, _, fy = Physics.Raycast(x + fwdX * 1.4, y + 2.5, z + fwdZ * 1.4, 0, -1, 0, 6.0)
        local hb, nB, _, by = Physics.Raycast(x - fwdX * 1.4, y + 2.5, z - fwdZ * 1.4, 0, -1, 0, 6.0)
        if hf and hb and nF ~= nil and nB ~= nil
            and string.sub(nF, 1, 10) ~= "Checkpoint" and string.sub(nB, 1, 10) ~= "Checkpoint"
            and string.sub(nF, 1, 8) ~= "BoostPad" and string.sub(nB, 1, 8) ~= "BoostPad" then
            local dy = clamp(fy - by, -1.8, 1.8)
            targetPitch = math.deg(math.atan(dy / 2.8))
        end

        local hl, nL, _, ly = Physics.Raycast(x - rightX * 0.9, y + 2.5, z - rightZ * 0.9, 0, -1, 0, 6.0)
        local hr, nR, _, ry = Physics.Raycast(x + rightX * 0.9, y + 2.5, z + rightZ * 0.9, 0, -1, 0, 6.0)
        if hl and hr and nL ~= nil and nR ~= nil
            and string.sub(nL, 1, 10) ~= "Checkpoint" and string.sub(nR, 1, 10) ~= "Checkpoint"
            and string.sub(nL, 1, 8) ~= "BoostPad" and string.sub(nR, 1, 8) ~= "BoostPad" then
            local dySide = clamp(ry - ly, -1.2, 1.2)
            targetRoll = targetRoll + math.deg(math.atan(dySide / 1.8))
        end
    else
        targetPitch = clamp(vy * 1.5, -18.0, 18.0)
    end

    pitchDeg = lerp(pitchDeg, targetPitch, dt * 10.0)
    rollDeg = lerp(rollDeg, targetRoll, dt * 10.0)
    Transform.SetRotation(pitchDeg, yawDeg, rollDeg)

    -- Keep car inside terrain safety bounds
    if y < -10.0 or math.abs(x) > 77.0 or math.abs(z) > 77.0 then
        resetToCheckpoint()
    end

    -- Exhaust Particle VFX
    if boosting then
        Particles.SetRate(65.0, "ExhaustFX")
        Particles.SetColors(1.0, 0.65, 0.15, 0.95, 0.25, 0.55, 1.0, 0.0, "ExhaustFX")
    elseif math.abs(throttle) > 0.1 then
        Particles.SetRate(28.0, "ExhaustFX")
        Particles.SetColors(0.85, 0.82, 0.76, 0.55, 0.45, 0.45, 0.45, 0.0, "ExhaustFX")
    else
        Particles.SetRate(8.0, "ExhaustFX")
        Particles.SetColors(0.75, 0.75, 0.75, 0.35, 0.45, 0.45, 0.45, 0.0, "ExhaustFX")
    end

    -- ================= HUD =================
    local vw, vh = UI.GetViewportSize()
    if vw <= 0 then vw = 1280 end
    if vh <= 0 then vh = 720 end

    -- Top-left Race Panel
    UI.Panel(18, 18, 250, 142, 0.07, 0.09, 0.13, 0.82, 8)
    UI.Text("HERON OFF-ROAD RALLY", 30, 28, 14, 0.35, 0.85, 0.98, 1.0)
    UI.Text(string.format("LAP:  %d / %d", lap, maxLaps), 30, 52, 20, 1.0, 1.0, 1.0, 1.0)
    UI.Text(string.format("GATE: %d / %d", nextCheckpoint, totalCheckpoints), 30, 78, 16, 0.85, 0.95, 0.75, 1.0)
    UI.Text("TIME: " .. fmtTime(raceTime), 30, 102, 15, 0.92, 0.94, 0.98, 1.0)
    local bestStr = bestLap and fmtTime(bestLap) or "--:--.--"
    UI.Text(string.format("BEST: %s   PTS: %d", bestStr, score), 30, 126, 13, 0.98, 0.82, 0.28, 1.0)

    -- Top-center Gate Distance & Controls
    local cpDist = Scene.DistanceTo("Checkpoint_" .. tostring(nextCheckpoint))
    local navStr = string.format("NEXT GATE #%d  (%.0fm)   |   WASD Drive   Space Nitro   R Reset", nextCheckpoint, math.max(0.0, cpDist))
    UI.Panel(vw * 0.5 - 245, 18, 490, 34, 0.07, 0.09, 0.13, 0.72, 6)
    UI.Text(navStr, vw * 0.5 - 230, 26, 13, 0.92, 0.95, 1.0, 1.0)

    if bannerTimer > 0.0 and not finished then
        UI.Panel(vw * 0.5 - 190, 62, 380, 38, 0.08, 0.14, 0.22, 0.86, 8)
        UI.Text(bannerText, vw * 0.5 - 165, 71, 16, 0.35, 0.95, 0.65, 1.0)
    end

    -- Bottom-right Speedometer & Nitro
    local kmh = math.floor(math.abs(fwdSpeed) * 3.6 + 0.5)
    local px = vw - 250
    local py = vh - 122
    UI.Panel(px, py, 230, 102, 0.07, 0.09, 0.13, 0.82, 8)
    UI.Text(string.format("%d km/h", kmh), px + 16, py + 12, 24, 1.0, 1.0, 1.0, 1.0)
    UI.Bar(px + 16, py + 46, 198, 12, clamp(kmh / 140.0, 0.0, 1.0), 0.20, 0.85, 0.45, 1.0)
    UI.Text("NITRO", px + 16, py + 66, 11, 0.72, 0.85, 0.98, 1.0)
    UI.Bar(px + 16, py + 82, 198, 10, nitro, 0.15, 0.78, 0.98, 1.0)

    -- Finish Overlay
    if finished then
        UI.Panel(vw * 0.5 - 210, vh * 0.5 - 95, 420, 185, 0.06, 0.08, 0.12, 0.92, 12)
        UI.Text("RACE COMPLETE!", vw * 0.5 - 115, vh * 0.5 - 70, 28, 0.98, 0.82, 0.22, 1.0)
        UI.Text(string.format("Total Time: %s   Score: %d", fmtTime(raceTime), score), vw * 0.5 - 145, vh * 0.5 - 22, 16, 0.92, 0.95, 1.0, 1.0)
        if UI.Button("Play Again", vw * 0.5 - 75, vh * 0.5 + 24, 150, 40) then
            restartRace()
        end
    end
end
