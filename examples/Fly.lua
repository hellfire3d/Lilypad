-- ENTSTRGenUpdateBonusFly, ent_gen.c
local fly = script.Parent
local base = fly.Position
local buzz = script.Buzz
local playing = false
if buzz then
    game.SoundUpdate:connect(function()
        if fly.Parent and fly.Visible then
            playing = buzz:Follow(game.Players.Player1.Character, fly.Position)
        elseif playing then
            buzz:Stop()
            playing = false
        end
    end)
end
local function hover(tick)
    if fly.Parent and fly.Visible and not fly.Grabbed then
        local frame = (workspace.VBlankPhase or 0) + tick * 2
        local angle = (script.Phase.Value + frame * script.Speed.Value) % 4096
        local sine = math.floor(math.sin(angle * math.pi / 2048) * 4096 + 0.5)
        fly.Position = base + Vector3.new(0, 64 + math.floor(sine / 64), 0)
        if playing then
            local pitch = 64 - workspace.Random:Next() % 16 + (workspace.Random:Next() % 4) * 8
            local wave = math.floor(math.sin(frame * math.pi / 8) * 4096 + 0.5)
            buzz:SetPitchBend((pitch - math.floor(wave / 256) - 64) / 64)
        end
    end
end

local active = true
local available = fly.Visible
local function leave()
    active = false
    available = fly.Visible
    fly.Visible = false
    fly.Position = base
    if playing then
        buzz:Stop()
        playing = false
    end
end
local function enter()
    active = true
    fly.Visible = available
end
game.Loaded:connect(function()
    if script.UseMapGroups.Value and workspace.LiveEntities then
        leave()
        workspace.LiveEntities:Track(script, hover, leave, enter)
    else
        game.Tick:connect(hover)
    end
end)
game.Respawned:connect(function(_, reason)
    fly.Position = base
    fly.Grabbed = false
    fly.Targeted = false
    if reason == "Restart" and not active then
        leave()
    end
end)
