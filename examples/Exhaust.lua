-- PARTICLE.C PGIN_hilite_exhaust, Hilite_exhaust_add/move/disp.
local vehicle = script.Parent
local random = workspace.Random
local motion = script.Motion
local appearance = script.Appearance
local V = Vector3.new
local min = math.min
local particles = {}
local slot = 1
local origin
local x
local y
local z
local function reset()
    for _, particle in pairs(particles) do
        particle.billboard:Destroy()
    end
    particles = {}
    slot = 1
    origin = nil
end

local function spread()
    local width = motion.Spread.Value
    if width == 0 then
        return 0
    end
    return random:Next() % (2 * width) - width
end

local function emit(capacity)
    local v = motion.Velocity.Value + V(spread(), spread(), 0)
    local d = x * v.X + y * v.Y + z * v.Z
    local speed = V(math.floor(d.X / 4096), math.floor(d.Y / 4096), math.floor(d.Z / 4096))
    if particles[slot] then
        particles[slot].billboard:Destroy()
    end
    local billboard = Instance.new("SpriteBillboard")
    billboard.Position = origin
    billboard.Parent = script
    particles[slot] = { billboard = billboard, speed = speed, life = script.Lifetime.Value }
    slot = slot % capacity + 1
end

workspace.LiveEntities:TrackEffect(script, function(tick, closing)
    -- The final generator step keeps the last live attachment matrix.
    if not closing or not origin then
        origin = vehicle.Position + vehicle:WorldVector(script.Offset.Value * vehicle.Scale)
        x = vehicle.AxisX
        y = vehicle.AxisY
        z = vehicle.AxisZ
    end
    local capacity = math.max(0, script.Capacity.Value)
    if slot > capacity then
        slot = 1
    end
    if capacity > 0 and random:OneIn(script.Chance.Value) then
        emit(capacity)
    end
    local tint = vehicle.Tint
    for i, particle in pairs(particles) do
        local billboard = particle.billboard
        particle.life = particle.life - 1
        if i > capacity or particle.life <= 0 then
            billboard:Destroy()
            particles[i] = nil
        else
            billboard.Position = billboard.Position + particle.speed
            particle.speed = particle.speed + V(0, motion.Gravity.Value, 0)
            billboard.Visible = not closing and vehicle.Visible
            if billboard.Visible then
                local c = min(255, particle.life * appearance.FadeStep.Value)
                billboard.Image = appearance.Image.Value
                billboard.BlendMode = appearance.BlendMode.Value
                billboard.Scale = appearance.Scale.Value
                billboard.DepthOffset = appearance.DepthOffset.Value
                billboard.ImageTint = V(min(c, tint.X), min(c, tint.Y), min(c, tint.Z))
            end
        end
    end
end, reset)
