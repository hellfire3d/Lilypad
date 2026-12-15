-- gamesys.C GameMainloopSingleStartUpdate and HUD.C UpdateHUDScript.
-- The sprite pass displays the preceding update, before the game clock runs.
local player = game.Players.Player1
local panel = script.Target.Value
local floor = math.floor
local frogs = panel.Frogs:GetChildren()
local starts = {}
for _, icon in ipairs(frogs) do
    starts[icon] = icon.Position
end
local age
local limit
local split
local filled
local function reset()
    player.IntroActive = player.Motion.bounce ~= nil
    age = nil
    filled = false
    panel.Visible = false
    for _, icon in ipairs(frogs) do
        icon.Position = starts[icon]
    end
end
reset()
game.Respawned:connect(reset)

local function setup()
    age = 0
    limit = player.Time
    split = 0
    for _, icon in ipairs(frogs) do
        split = math.max(split, icon.InitialDelay + script.GatherTicks.Value + 1)
    end
    -- SetupHUDScript captures the full time before the bar resets to six.
    local seconds = math.min(99, math.ceil(limit / 30))
    panel.Clock.Tens.Image = script.Digits.Value["Digit" .. floor(seconds / 10)].Value
    panel.Clock.Units.Image = script.Digits.Value["Digit" .. (seconds % 10)].Value
    local prompts = {}
    for _, label in ipairs(panel.Prompts:GetChildren()) do
        label.Visible = false
        if label.Enabled ~= false then
            prompts[#prompts + 1] = label
        end
    end
    if #prompts > 0 then
        prompts[1 + workspace.Random:Next() % #prompts].Visible = true
    end
    player.Time = script.CountFrom.Value * 30
end

local function gather(icon)
    local duration = math.max(1, script.GatherTicks.Value)
    local n = math.min(duration, math.max(0, age - icon.InitialDelay))
    return starts[icon]:Lerp(icon.GatherTarget, n / duration)
end

game.Tick:connect(function()
    panel.Visible = player.IntroActive and age ~= nil
    if not panel.Visible then
        return
    end
    local scatter = age - split
    panel.Clock.Visible = scatter >= 0
    panel.Prompts.Visible = scatter >= 0
    panel.Frogs.Visible = scatter <= script.ScatterTicks.Value
    if not panel.Frogs.Visible then
        return
    end
    for _, icon in ipairs(frogs) do
        icon.ImageTick = age
        if scatter < 0 then
            icon.Position = gather(icon)
        else
            local delta = script.ScatterStep.Value * scatter
            icon.Position = icon.GatherTarget + UDim2.fromOffset(delta.X, delta.Y)
        end
    end
end)

game.PostSimulation:connect(function()
    if not player.IntroActive or not player.Motion.hasBounced then
        return
    end
    if not age then
        setup()
    else
        age = age + 1
    end
    if age < split then
        return
    end
    -- The last gather update enables both the scatter and timer immediately.
    if not filled then
        if player.Time > limit then
            player.Time = limit
            filled = true
        else
            player.Time = player.Time + 30
        end
    end
    if filled and age > split + script.ScatterTicks.Value then
        player.IntroActive = false
    end
end)
