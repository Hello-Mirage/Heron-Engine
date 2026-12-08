-- Multi-Mode Rally Chase Camera ([C] toggles Chase / Wide / Hood)

local camYaw = 0.0
local camPitch = -14.0
local camX, camY, camZ = 54.0, 8.0, 11.0
local initialized = false

local camMode = 1
local wasCPressed = false
local modes = {
    { name = "CHASE", dist = 10.5, height = 4.2, pitch = -14.0, followRate = 6.5, rayClamp = true },
    { name = "WIDE",  dist = 15.5, height = 6.4, pitch = -18.0, followRate = 5.0, rayClamp = true },
    { name = "HOOD",  dist = -1.2, height = 1.45, pitch = -5.0, followRate = 18.0, rayClamp = false }
}

local function clamp(x, lo, hi)
    if x < lo then return lo end
    if x > hi then return hi end
    return x
end

local function lerpAngleDeg(a, b, t)
    local diff = (b - a + 180.0) % 360.0 - 180.0
    return a + diff * clamp(t, 0.0, 1.0)
end

function OnCreate()
    local cx, cy, cz = Scene.GetEntityPosition("PlayerCar")
    local _, cyaw, _ = Scene.GetEntityRotation("PlayerCar")
    camYaw = cyaw
    local m = modes[camMode]
    camPitch = m.pitch
    local rad = math.rad(camYaw)
    camX = cx + math.sin(rad) * m.dist
    camY = cy + m.height
    camZ = cz + math.cos(rad) * m.dist
    Transform.SetPosition(camX, camY, camZ)
    Transform.SetRotation(camPitch, camYaw, 0.0)
    initialized = true
end

function OnUpdate(dt)
    if not initialized then OnCreate() end
    if dt <= 0.0 then return end
    if dt > 0.05 then dt = 0.05 end

    local cDown = Input.IsKeyPressed("C")
    if cDown and not wasCPressed then
        camMode = (camMode % #modes) + 1
    end
    wasCPressed = cDown

    local m = modes[camMode]
    local cx, cy, cz = Scene.GetEntityPosition("PlayerCar")
    local _, carYaw, _ = Scene.GetEntityRotation("PlayerCar")

    camYaw = lerpAngleDeg(camYaw, carYaw, 1.0 - math.exp(-m.followRate * dt))
    camPitch = camPitch + (m.pitch - camPitch) * (1.0 - math.exp(-8.0 * dt))

    local rad = math.rad(camYaw)
    local fwdX = -math.sin(rad)
    local fwdZ = -math.cos(rad)

    local targetX = cx - fwdX * m.dist
    local targetZ = cz - fwdZ * m.dist
    local targetY = cy + m.height

    if m.rayClamp then
        local hit, hitName, _, hy, _ = Physics.Raycast(targetX, targetY + 10.0, targetZ, 0.0, -1.0, 0.0, 30.0)
        if hit and hitName ~= "PlayerCar" and targetY < hy + 1.8 then
            targetY = hy + 1.8
        end
    end

    local posAlpha = (camMode == 3) and 1.0 or (1.0 - math.exp(-10.5 * dt))
    camX = camX + (targetX - camX) * posAlpha
    camY = camY + (targetY - camY) * posAlpha
    camZ = camZ + (targetZ - camZ) * posAlpha

    Transform.SetPosition(camX, camY, camZ)
    Transform.SetRotation(camPitch, camYaw, 0.0)

    local vw, _ = UI.GetViewportSize()
    if vw <= 0 then vw = 1280 end
    UI.Panel(vw - 178, 18, 160, 32, 0.07, 0.09, 0.13, 0.78, 6)
    UI.Text("[C] CAM: " .. m.name, vw - 166, 26, 13, 0.35, 0.85, 0.98, 1.0)
end
