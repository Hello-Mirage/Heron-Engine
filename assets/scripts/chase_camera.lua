-- Smooth Rally Chase Camera

local camYaw = 0.0
local camX, camY, camZ = 54.0, 8.0, 11.0
local initialized = false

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
    local rad = math.rad(camYaw)
    camX = cx + math.sin(rad) * 10.5
    camY = cy + 4.3
    camZ = cz + math.cos(rad) * 10.5
    Transform.SetPosition(camX, camY, camZ)
    Transform.SetRotation(-14.0, camYaw, 0.0)
    initialized = true
end

function OnUpdate(dt)
    if not initialized then OnCreate() end
    if dt <= 0.0 then return end
    if dt > 0.05 then dt = 0.05 end

    local cx, cy, cz = Scene.GetEntityPosition("PlayerCar")
    local _, carYaw, _ = Scene.GetEntityRotation("PlayerCar")

    camYaw = lerpAngleDeg(camYaw, carYaw, 1.0 - math.exp(-6.5 * dt))
    local rad = math.rad(camYaw)
    local fwdX = -math.sin(rad)
    local fwdZ = -math.cos(rad)

    local targetX = cx - fwdX * 10.5
    local targetZ = cz - fwdZ * 10.5
    local targetY = cy + 4.2

    -- Keep chase camera above terrain surface
    local hit, _, _, hy, _ = Physics.Raycast(targetX, targetY + 10.0, targetZ, 0.0, -1.0, 0.0, 30.0)
    if hit and targetY < hy + 1.8 then
        targetY = hy + 1.8
    end

    local posAlpha = 1.0 - math.exp(-10.0 * dt)
    camX = camX + (targetX - camX) * posAlpha
    camY = camY + (targetY - camY) * posAlpha
    camZ = camZ + (targetZ - camZ) * posAlpha

    Transform.SetPosition(camX, camY, camZ)
    Transform.SetRotation(-14.0, camYaw, 0.0)
end
