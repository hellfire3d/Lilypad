-- CAMERA.C ResetCamera / UpdateCamera and ZONE.C. All offsets and
-- interpolation steps are in original map units, at 30 ticks per second.
local player = game.Players.Player1
local camera = workspace.Camera
local frog = player.Character
local m = player.Motion
local timing = script.Timing
local tracking = script.Follow
local axes = assert(camera.Rotation, "CameraRotation must run before CameraController")
local V = Vector3.new
local floor = math.floor
local abs = math.abs
local function trunc(x)
    return x < 0 and math.ceil(x) or floor(x)
end
local function round(x)
    return floor(x + 0.5)
end
local function approach(p, t, n)
    local d = t - p
    return p + V(trunc(d.X / n), trunc(d.Y / n), trunc(d.Z / n))
end
local function follow(x, target)
    local d = target - x
    if abs(d) < math.max(2, tracking.SnapDistance.Value) then
        return target
    end
    return x + trunc(d / 2)
end
local function flag(zone, bit)
    return zone and floor(zone.Flags / bit) % 2 == 1
end
local function inside(p, region)
    local lo = region.Minimum
    local hi = region.Maximum
    return p.X >= lo.X and p.X <= hi.X and p.Z >= lo.Z and p.Z <= hi.Z
end
local function contains(p, zone)
    if not zone.Parent or not zone.Enabled or not inside(p, zone) then
        return false
    end
    local regions = false
    for _, part in ipairs(zone:GetChildren()) do
        if part.ClassName == "CameraRegion" then
            regions = true
            if inside(p, part) then
                return true
            end
        end
    end
    return not regions
end

local zones = {}
local view = {}
player.View = view
for _, item in ipairs(workspace:GetDescendants()) do
    if item.ClassName == "CameraZone" then
        zones[#zones + 1] = item
    end
end
function view:locate(p)
    if self.zone and contains(p, self.zone) then
        return
    end
    self.zone = nil
    for _, zone in ipairs(zones) do
        if contains(p, zone) then
            self.zone = zone
            return
        end
    end
end

-- A child Camera stores an eye offset and a look direction. Recover the
-- original pair of short vectors before interpolating or rotating either.
local function shotOffsets(shot)
    if not shot or shot.Distance <= 0 then
        return camera.DefaultSource, camera.DefaultTarget
    end
    local p = shot.Position
    local r = math.rad(shot.Pitch)
    local y = math.rad(shot.Yaw)
    local d = math.cos(r) * shot.Distance
    return V(round(p.X), round(p.Y), round(p.Z)),
        V(
            round(p.X + d * math.sin(y)),
            round(p.Y + shot.Distance * math.sin(r)),
            round(p.Z + d * math.cos(y))
        )
end

local function preset(shot)
    if not shot or shot.ClassName ~= "Camera" or not shot.Heading or shot.Distance <= 0 then
        return
    end
    local eye, at = shotOffsets(shot)
    local yaw = shot.Heading * 90
    return game:RotateY(eye, yaw), game:RotateY(at, yaw)
end

local function offsets(zone, heading)
    local shot
    if zone then
        for _, child in ipairs(zone:GetChildren()) do
            if child.ClassName == "Camera" and child.Distance > 0 then
                if child.Heading == heading then
                    shot = child
                    break
                end
                if child.Heading == 0 then
                    shot = child
                end
            end
        end
    end
    player.ZoneCamera = shot
    return shotOffsets(shot)
end

local function look(eye, at)
    view.eye = eye
    view.at = at
    local rightAxis, downAxis, forwardAxis = camera:LookAt(eye, at)
    view.rightAxis = rightAxis
    view.downAxis = downAxis
    view.forwardAxis = forwardAxis
    view.yaw = camera.Yaw
    local north, quarter = axes:controls(at - eye, view.rightAxis, view.downAxis, view.forwardAxis)
    view.north = north
    view.quarter = quarter
end

local function heading()
    return axes:heading(m.support)
end
function view:changeSupport(nextItem)
    axes:transfer(m.support, nextItem)
end
function view:alignToLand()
    if self.twist == 0 then
        axes:align()
    end
end
local function choose(direction, ticks)
    view.heading = direction
    view.timer = ticks
    local nextEye, nextAt = offsets(view.active, direction)
    view.nextEye = nextEye
    view.nextAt = nextAt
end
local function startTurn(sign, quarters)
    view.twist = sign
    view.turns = quarters
    view.turnTicks = math.max(1, math.min(1024, timing.TurnTicks.Value))
end
function view:turn(sign)
    local z = self.active
    if z and z.Direction >= 0 and not flag(z, 4) then
        return false
    end
    startTurn(sign, 1)
    choose((heading() + sign) % 4, self.turnTicks)
    return true
end

local function changeZone(p)
    if flag(view.active, 8) then
        if view.zone then
            view.origin = V(view.origin.X, 0, view.origin.Z)
        else
            view.origin = V(view.origin.X, p.Y, view.origin.Z)
            view.source = camera.DefaultSource
            view.target = camera.DefaultTarget
        end
    end
    view.active = view.zone
    if flag(view.active, 8) then
        view.origin = V(view.origin.X, (view.renderEye or view.eye).Y, view.origin.Z)
    end
    local dir = heading()
    if view.zone and view.zone.Direction >= 0 then
        local delta = (view.zone.Direction - dir) % 4
        if delta ~= 0 then
            startTurn(delta == 3 and -1 or 1, delta == 2 and 2 or 1)
        end
        dir = view.zone.Direction
    end
    choose(dir, math.max(1, timing.ZoneTicks.Value))
end

local function rotatedOffsets()
    local twist = 0
    if view.twist ~= 0 then
        twist = trunc(view.twist * 1024 / view.turnTicks)
        local sign = view.twist < 0 and -1 or 1
        view.twist = view.twist + sign
        if abs(view.twist) > view.turnTicks * view.turns then
            m.angle = (m.angle + sign * view.turns) % 4
            view.twist = 0
        end
    end
    return axes:offsets(m.support, twist, view.twist == 0, view.source, view.target)
end

local function interpolate()
    view.source = approach(view.source, view.nextEye, view.timer)
    view.target = approach(view.target, view.nextAt, view.timer)
end
local function update()
    local p = view.focus or frog.Position
    if view.mode == "Fixed" then
        return
    end
    if view.mode == "Start" then
        if player.StartTimer <= view.timer then
            view.mode = "Sweep"
            view.active = view.zone
            choose(0, view.timer)
        end
        look(p + view.source, p + view.target)
        return
    elseif view.mode == "Sweep" then
        view.timer = view.timer - 1
        if view.timer == 0 then
            view.mode = "Follow"
            view.origin = p
            view.source = view.nextEye
            view.target = view.nextAt
        else
            interpolate()
        end
        look(p + view.source, p + view.target)
        return
    end

    if view.active ~= view.zone then
        changeZone(p)
    end
    if view.timer > 0 then
        interpolate()
        view.timer = view.timer - 1
    elseif player.State == "Playing" then
        local source, target = offsets(view.active, view.heading)
        view.source = source
        view.target = target
        view.nextEye = view.source
    end
    local y = p.Y
    local j = m.jump
    if
        not view.focus
        and j
        and j.mode ~= "Freefall"
        and j.mode ~= "Bounce"
        and player.State == "Playing"
    then
        local n = j.duration or (j.high and 15 or 6)
        y = m.oldY + trunc((n - j.left) * (m.y - m.oldY) / n)
    end
    local a, b = rotatedOffsets()
    local absolute = flag(view.active, 8)
    y = absolute and view.nextEye.Y or math.min(0, y)
    local o = view.origin
    local step = math.max(1, tracking.VerticalStep.Value)
    o = V(follow(o.X, p.X), o.Y + math.max(-step, math.min(step, y - o.Y)), follow(o.Z, p.Z))
    view.origin = o
    if absolute then
        look(V(o.X + a.X, o.Y, o.Z + a.Z), V(o.X + b.X, b.Y, o.Z + b.Z))
    else
        look(o + a, o + b)
    end
end

local function reset()
    view.focus = nil
    view.renderEye = nil
    player.ZoneCamera = nil
    view.mode = "Start"
    view.zone = nil
    view.active = nil
    local source, target = preset(script.OpeningCamera.Value)
    view.source = source
    view.target = target
    if not view.source then
        view.source = camera.DefaultSource
        view.target = camera.DefaultTarget
    end
    axes:reset()
    view.twist = 0
    view.timer = math.max(1, timing.SweepTicks.Value)
    view:locate(frog.Position)
    camera.Cut = (camera.Cut or 0) + 1
    update()
end
--- Start the rescue zoom. Pass a Camera to override CheckpointCamera for this rescue.
--- Returns false if the zone suppresses zoom or the shot is missing or unused.
function player:ShowCheckpointCamera(shot)
    if flag(view.active, 16) then
        return false
    end
    local eye, at = preset(shot or script.CheckpointCamera.Value)
    if not eye then
        return false
    end
    view.nextEye = eye
    view.nextAt = at
    view.timer = math.max(1, timing.CheckpointTicks.Value)
    return true
end
reset()
game.Respawned:connect(reset)
-- FrogKill selects CAMERA_MODE_FIXED. The death timer is set by
-- ControlFrog, but UpdateCamera leaves the last matrix in place.
game.Died:connect(function()
    view.mode = "Fixed"
end)
game.Tick:connect(function()
    update()
    view.renderEye = view.eye
    if camera.ShakeOffset then
        local offset = camera:ShakeOffset(view.eye, view.at, view.rightAxis, view.downAxis)
        camera.Position = offset and view.at + offset or view.at
        if offset then
            view.renderEye = view.eye + offset
        end
    end
    if player.StartTimer > 0 then
        player.StartTimer = player.StartTimer - 1
    end
end)
