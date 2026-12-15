-- ENTSTRCavUpdateFatFireFly uses a faster bob and an occasional buzz.
local fly = script.Parent
local base = fly.Position
local visible = fly.Visible
local active = false
local collected = false
local frog = game.Players.Player1.Character
local function update(tick)
    if collected then
        fly.Visible = false
        return
    end
    if not fly.Visible or fly.Grabbed then
        return
    end
    -- MRFrame_number already includes the opening pair of VBlanks.
    local frame = (workspace.VBlankPhase or 0) + (tick + 1) * 2
    local phase = (script.Phase.Value + frame * script.Speed.Value) % 4096
    local sine = math.floor(math.sin(phase * math.pi / 2048) * 4096 + 0.5)
    fly.Position = base + Vector3.new(0, math.floor(sine / 32), 0)
    if script.Chance.Value > 1 and workspace.Random:Next() % script.Chance.Value == 1 then
        local d = frog.Position - fly.Position
        if math.sqrt(d.X * d.X + d.Y * d.Y) < script.Threshold.Value ^ 2 then
            script.Buzz:Play()
        end
    end
end
local function leave()
    active = false
    fly.Visible = false
    fly.Position = base
end
local function enter()
    active = true
    fly.Visible = visible and not collected
end
game.Loaded:connect(function()
    leave()
    workspace.LiveEntities:Track(script, update, leave, enter)
end)
game.PickupEaten:connect(function(item, mouth)
    if item ~= fly then
        return
    end
    collected = true
    if mouth then
        fly.Position = mouth
        fly.Visible = true
    end
end)
game.Respawned:connect(function(_, reason)
    if reason == "Restart" then
        collected = false
        fly.Visible = active and visible
    end
    fly.Position = base
end)
