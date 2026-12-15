-- FROG.C FrogUpdateCroak and FrogGetNearestCheckpoint.
local player = game.Players.Player1
local frog = script.Parent
local sac = script.Sac.Value
local light = game.Lighting.Darkness
local floor = math.floor
local requested
local elapsed
local initial

local function echo()
    local nearest = nil
    local best = script.EchoRange.Value ^ 2
    for _, goal in ipairs(player:GetCheckpoints()) do
        if goal.Parent and goal.Visible then
            local p = goal.Position - frog.Position
            local distance = p.X * p.X + p.Y * p.Y + p.Z * p.Z
            if distance < best then
                nearest = goal
                best = distance
            end
        end
    end
    local gold = player.GoldTarget
    if gold and gold.Parent and gold.Visible then
        local d = gold.Position - frog.Position
        if d.X * d.X + d.Y * d.Y + d.Z * d.Z < best then
            nearest = gold
        end
    end
    if nearest and nearest.Echo then
        nearest.Echo:fire(player)
    end
end

local function finish()
    requested = false
    elapsed = nil
    if not initial then
        return
    end
    sac.Visible = initial.visible
    sac.Scale = initial.scale
    light.OuterRadiusSquared = initial.outer
    light.InnerRadiusSquared = initial.inner
    light.Croaking = false
    initial = nil
end
game.Respawned:connect(finish)

local function start()
    player.HelpRequested:fire("Croak")
    script.Call:Play()
    light.Croaking = true
    local outer = light.OuterRadiusSquared or (light.MaxRadius * 256) ^ 2
    local inner = light.InnerRadiusSquared or math.max(1, outer - 0x100000)
    initial = {
        visible = sac.Visible,
        scale = sac.Scale,
        outer = light.OuterRadiusSquared,
        inner = light.InnerRadiusSquared,
        baseOuter = outer,
        baseInner = inner,
        rate = floor(outer / script.InflateTicks.Value),
    }
    elapsed = 0
    sac.Visible = true
    sac.Scale = script.MinScale.Value
end

-- The original scales only the throat part, in 12-bit fixed point.
local function inflate(n, d)
    local span = (script.PeakScale.Value - script.MinScale.Value) * 4096
    sac.Scale = script.MinScale.Value + floor(n * span / d) / 4096
    local extra = initial.rate * floor(script.InflateTicks.Value * n / d)
    light.OuterRadiusSquared = initial.baseOuter + extra
    light.InnerRadiusSquared = initial.baseInner + extra
end

assert(
    script.InflateTicks.Value >= 1 and script.DeflateTicks.Value >= 1 and script.HoldTicks.Value >= 0,
    "Croak requires positive inflate and deflate times and a nonnegative hold"
)
game.KeyPressed:connect(function(key)
    if
        not player.ReadCommand
        and key == script.Key.Value
        and not elapsed
        and player.State == "Playing"
        and player.Time > 0
    then
        requested = true
    end
end)
game.Tick:connect(function()
    if requested then
        requested = false
        if player.State == "Playing" then
            start()
        end
        return
    end
    if not elapsed then
        return
    end
    elapsed = elapsed + 1
    local release = elapsed - script.InflateTicks.Value - script.HoldTicks.Value
    if elapsed <= script.InflateTicks.Value then
        inflate(elapsed, script.InflateTicks.Value)
    elseif release >= script.DeflateTicks.Value then
        finish()
        echo()
    elseif release > 0 then
        inflate(script.DeflateTicks.Value - release, script.DeflateTicks.Value)
    end
end)
