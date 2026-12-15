-- ENTSTRCavCreateFroggerLight / ENTSTRCavUpdateFroggerLight.
local light = script.Target.Value
local floor = math.floor
local function setRadius(r)
    light.OuterRadiusSquared = r
    light.InnerRadiusSquared = r < 0x100000 and 1 or r - 0x100000
end
local function reset()
    if light.Enabled then
        setRadius((light.MaxRadius * 256) ^ 2)
    end
end
reset()
-- The immortal light survives deaths and checkpoints.
game.Respawned:connect(function(_, reason)
    if reason == "Restart" then
        reset()
    end
end)

-- FadeLiveEntity uses horizontal distance, unlike the map vertex lighting.
local entities = {}
for _, item in ipairs(workspace:GetDescendants()) do
    if item.ClassName == "MeshEntity" and item.FadeWithLight then
        entities[#entities + 1] = item
    end
end
local function brightness(position)
    local d = position - light.Target.Position
    local distance = d.X * d.X + d.Z * d.Z
    local inner = light.InnerRadiusSquared
    local outer = light.OuterRadiusSquared
    if distance <= inner then
        return 128
    end
    if distance >= outer then
        return 0
    end
    local fall = floor(128 * 65536 / (outer - inner))
    return math.max(0, 128 - floor((distance - inner) * fall / 65536))
end
game.PostSimulation:connect(function()
    for _, item in ipairs(entities) do
        item.LightScale = light.Enabled
                and light.OuterRadiusSquared
                and item.FadeWithLight
                and brightness(item.Position)
            or nil
    end
end)

game.Tick:connect(function()
    if not light.Enabled or light.Croaking then
        return
    end
    local maximum = (light.MaxRadius * 256) ^ 2
    local radius = math.min(maximum, light.OuterRadiusSquared or maximum)
    if radius > (light.MinRadius * 256) ^ 2 then
        radius = radius - floor(floor(light.Decay * 256 / 30) ^ 2 / 256)
    end
    setRadius(radius)
end)

-- ADD_FROG_LIGHT adds to both squared radii before the next clamp.
game.PickupEaten:connect(function(item)
    local amount
    if item.Kind == "glow_worm" then
        amount = script.GlowWorm.Value
    elseif item.Kind == "fat_fire_fly" then
        amount = script.FireFly.Value
        local player = game.Players.Player1
        player.PowerUps.SuperLight = true
        player.HelpRequested:fire("SuperLight", true)
    else
        return
    end
    local outer = light.OuterRadiusSquared or (light.MaxRadius * 256) ^ 2
    local inner = light.InnerRadiusSquared or math.max(1, outer - 0x100000)
    light.OuterRadiusSquared = outer + amount * 65536
    light.InnerRadiusSquared = inner + amount * 65536
end)
