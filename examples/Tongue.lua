-- FROG.C FrogGetNearestTongueTarget and EFFECTS.C StartTongue / UpdateEffects.
local player = game.Players.Player1
local frog = script.Parent
local V = Vector3.new
local floor = math.floor
local baseScale = frog.Scale
local ribbon = {
    Points = {},
    Image = script.Tip.Value,
    Color = V(160, 32, 0),
    TipColor = V(192, 32, 0),
    Pulse = 0,
    TipSize = script.TipSize.Value,
    DepthOffset = script.DepthOffset.Value,
}
table.insert(game.Ribbons, ribbon)
player.Tongue = script
local active
local section
local target
local hold
local green
local up
local size
local remaining
local growing
local targets = {}
for _, item in ipairs(workspace:GetDescendants()) do
    if item.ClassName == "MeshEntity" or item.ClassName == "SpriteBillboard" then
        targets[#targets + 1] = item
    end
end
local pausedRunner
local function release(restarting)
    if target then
        target.Targeted = false
        target.Grabbed = false
        if pausedRunner and not restarting then
            target.RunnerActive = true
        end
    end
    target = nil
    pausedRunner = false
end
local function reset(_, reason)
    release(reason == "Restart")
    active = nil
    section = 0
    target = nil
    hold = 0
    size = 4096
    remaining = 0
    growing = false
    ribbon.Points = {}
    frog.Scale = baseScale
end
reset()
game.Respawned:connect(reset)

function player:Lick()
    if active or self.State ~= "Playing" then
        return
    end
    self.IdleTicks = 0
    self.HelpRequested:fire("Tongue")
    script.Slurp:Play()
    local best = (self.PowerUps.SuperTongue and script.SuperRange.Value or script.Range.Value) ^ 2
    local nearby = self.Nearby and self:Nearby(targets, frog.Position) or targets
    for _, fly in ipairs(nearby) do
        if fly.Parent and fly.Tongueable and fly.Visible and not fly.Targeted then
            local d = fly.Position - frog.Position
            local r = d.X * d.X + d.Y * d.Y + d.Z * d.Z
            if r < best and (not self.CanSee or self:CanSee(fly.Position)) then
                best = r
                target = fly
            end
        end
    end
    if target then
        target.Targeted = true
    end
    active = "Out"
    section = 0
    green = 64
    up = true
end

local function curve()
    local function rotate(v)
        return frog:WorldVector(v)
    end
    local a = frog.Position + rotate(script.Origin.Value)
    local b
    local c
    local d
    if target then
        d = target.Position
        b = a + rotate(V(0, 0, 256))
        local mid = b + d
        c = V(floor(mid.X / 2), floor(mid.Y / 2), floor(mid.Z / 2))
    else
        d = frog.Position + rotate(script.Eye.Value)
        b = a + rotate(V(0, 0, 128)) + rotate(V(128, 0, 0))
        c = a + rotate(V(0, 0, 128)) - rotate(V(128, 0, 0))
    end
    return game.Bezier(a, b, c, d, frog.AxisY)
end

local function display()
    local power = player.PowerUps.SuperTongue
    if not power then
        green = 32
    elseif up then
        if green < 143 then
            green = (green + floor(power / 16)) % 256
        else
            up = false
        end
    elseif green > 79 then
        green = (green - floor(power / 16)) % 256
    else
        up = true
    end
    ribbon.Color = V(160, green, 0)
    ribbon.TipColor = hold > 0 and target and V(96, 96, 96) or V(192, green, 0)
    ribbon.Pulse = target and hold * 4 or -(hold % 2) * 16
    local sample = curve()
    local points = {}
    for i = 0, section do
        local p, n = sample(floor(i * 2048 / script.Sections.Value))
        local function offset(width)
            return V(floor(n.X * width / 4096), floor(n.Y * width / 4096), floor(n.Z * width / 4096))
        end
        points[i + 1] =
            { Center = p, Left = p + offset(-script.HalfWidth.Value), Right = p
                + offset(script.HalfWidth.Value) }
    end
    ribbon.Points = points
    if target and active == "In" then
        target.Position = points[#points].Center
    end
end

-- UpdateFrogMatrix divides the remaining distance by the remaining
-- ticks, truncating toward zero in both directions.
local function resize()
    local goal = growing and floor(script.SwallowScale.Value * 4096) or 4096
    local increment = (goal - size) / remaining
    size = size + (increment < 0 and math.ceil(increment) or floor(increment))
    frog.Scale = baseScale * size / 4096
    remaining = remaining - 1
    if remaining == 0 and growing then
        growing = false
        remaining = script.ShrinkTicks.Value
    end
end

game.Tick:connect(function()
    if remaining > 0 then
        resize()
    end
    if not active then
        return
    end
    if target and (not target.Parent or not target.Visible) then
        release(false)
    end
    if active == "Out" then
        section = section + 1
        if section >= script.Sections.Value then
            active = "Grab"
            hold = script.GrabTicks.Value * (target and 1 or 2)
            if target then
                target.Grabbed = true
                if target.Path and target.PauseOnGrab ~= false and target.RunnerActive ~= false then
                    target.RunnerActive = false
                    pausedRunner = true
                end
            end
        end
    elseif active == "Grab" then
        hold = hold - 1
        if hold <= 0 then
            active = "In"
        end
    else
        section = section - 1
        if section == 0 then
            active = nil
            ribbon.Points = {}
            if target then
                local caught = target
                local mouth = curve()(0)
                caught.Visible = false
                caught.Targeted = false
                caught.Grabbed = false
                target = nil
                pausedRunner = false
                assert(
                    script.GrowTicks.Value >= 1
                        and script.GrowTicks.Value % 1 == 0
                        and script.ShrinkTicks.Value >= 1
                        and script.ShrinkTicks.Value % 1 == 0,
                    "GrowTicks and ShrinkTicks must be positive whole numbers"
                )
                growing = true
                remaining = script.GrowTicks.Value
                game.PickupEaten:fire(caught, mouth)
                script.Gulp:Play()
            end
            return
        end
    end
    display()
end)
