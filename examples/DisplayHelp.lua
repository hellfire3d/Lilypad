-- HUD.C DisplayHUDHelp and HUD_ITEM_HELP. First-use flags survive
-- LevelStart after deaths and rescues. A fresh game resets them.
local player = game.Players.Player1
local shown = {}
local label
local tint
local age
local function hide()
    if label then
        label.Visible = false
        label.Color = tint
        label = nil
    end
end
player.Restarted:connect(function()
    hide()
    shown = {}
end)
player.HelpRequested:connect(function(name, overwrite)
    if not overwrite and (shown[name] or (label and label.Visible)) then
        return
    end
    local nextLabel = script.Target.Value:FindFirstChild(name)
    if not nextLabel then
        return
    end
    hide()
    label = nextLabel
    tint = nextLabel.Color
    age = 0
    if not overwrite then
        shown[name] = true
    end
end)

game.Tick:connect(function()
    if not label then
        return
    end
    local fade = math.max(1, math.floor(script.FadeTicks.Value))
    local hold = math.max(0, math.floor(script.HoldTicks.Value))
    local remaining = 2 * fade + hold - age
    if remaining <= 1 then
        hide()
        return
    end
    -- MRSetTextColour advances by 8 per tick up to 128 (full modulation).
    label.Color = tint * (math.min(age, fade, remaining) / fade)
    label.Visible = true
    age = age + 1
end)
