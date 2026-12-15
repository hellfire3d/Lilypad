-- MRCreate3DSprite starts without an image. MRUpdateObjects supplies
-- the first frame on the following tick. The path runs even off screen.
local fly = script.Parent
local visible = fly.Visible
local collected = false
local first = math.max(0, fly.ImageTick or 0)
local age
local function leave()
    age = 0
    fly.Visible = false
end
local function advance()
    if collected then
        fly.Visible = false
        return
    end
    if age == 0 then
        fly.Visible = visible
    end
    fly.ImageTick = first + age
    age = age + 1
end
game.Loaded:connect(function()
    leave()
    workspace.LiveEntities:Track(script, advance, leave)
end)
game.Respawned:connect(function(_, reason)
    if reason == "Restart" then
        collected = false
        leave()
    end
end)

-- CavFireFlyCallBack adds directly to the squared radii.
game.PickupEaten:connect(function(item, mouth)
    if item ~= fly then
        return
    end
    collected = true
    -- UpdateEffects places the final sprite at section zero before retiring it.
    if mouth then
        fly.Position = mouth
        fly.Visible = true
    end
    game.Players.Player1:AddPoints(script.Points.Value)
    local light = game.Lighting.Darkness
    if light and light.OuterRadiusSquared then
        light.OuterRadiusSquared = light.OuterRadiusSquared + script.Light.Value
        light.InnerRadiusSquared = light.InnerRadiusSquared + script.Light.Value
    end
end)
