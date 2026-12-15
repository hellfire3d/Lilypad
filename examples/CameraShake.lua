-- CAMERA.C ShakeCamera. Frequency is the total angle swept over the
-- duration, in units of 4096 per revolution. A new impact replaces the old.
local camera = script.Parent
local V = Vector3.new
local floor = math.floor
local shake
local function sine(angle)
    return floor(math.sin(angle * math.pi / 2048) * 4096 + 0.5)
end
function camera:Shake(amplitude, ticks, frequency)
    if amplitude == 0 or ticks == 0 then
        shake = nil
        return
    end
    assert(ticks > 0 and ticks == floor(ticks), "Shake duration must be whole ticks")
    assert(
        frequency >= 8 and frequency == floor(frequency),
        "Shake frequency must be an integer of at least 8"
    )
    local angle = workspace.Random:Next() % 512 - 256
    shake = {
        duration = ticks,
        left = ticks,
        x = floor(sine(angle) * amplitude / 256),
        y = floor(sine(angle + 1024) * amplitude / 256),
        fx = frequency,
        fy = frequency + workspace.Random:Next() % floor(frequency / 8),
    }
end

local function component(amp, freq)
    local angle = floor((shake.duration - shake.left) * freq / shake.duration)
    local value = sine(angle) * amp * shake.left / shake.duration
    return floor((value < 0 and math.ceil(value) or floor(value)) / 65536)
end
-- MRPointMatrixAtVector uses the forward direction and the world Y axis.
-- Translate the whole shot so neither the aim nor the follow origin drifts.
function camera:ShakeOffset(eye, target, x, y)
    if not shake then
        return
    end
    if not x then
        local z = Vector3.normal4096(target - eye)
        x = Vector3.normal4096(V(z.Z, 0, -z.X))
        y = Vector3.cross4096(z, x)
    end
    local offset = x * component(shake.x, shake.fx) + y * component(shake.y, shake.fy)
    shake.left = shake.left - 1
    if shake.left == 0 then
        shake = nil
    end
    return V(floor(offset.X / 4096), floor(offset.Y / 4096), floor(offset.Z / 4096))
end
game.Respawned:connect(function()
    shake = nil
end)
