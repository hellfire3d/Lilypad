-- ENTSTRForUpdateHive, VisibilityCollisionCheck and PARTICLE.C For_swarm_disp.
local hive = script.Parent
local player = game.Players.Player1
local floor = math.floor
local V = Vector3.new
local stumps = {}
local center
local speed
local direction
local angle
local milling
local returning
for _, item in ipairs(hive.Parent:GetChildren()) do
    if item.Name == "TreeStump" then
        stumps[#stumps + 1] = item
    end
end

local function scaled(p, factor)
    return V(floor(p.X * factor / 4096), floor(p.Y * factor / 4096), floor(p.Z * factor / 4096))
end
local function near(p)
    return p.X * p.X + p.Y * p.Y + p.Z * p.Z <= 10000
end
local function seesFrog(target)
    local d = target - center
    local step = scaled(Vector3.normal4096(d), 16)
    local p = center
    for i = 1, floor(math.max(math.abs(d.X), math.abs(d.Y), math.abs(d.Z)) / 16) do
        p = p + step
        if near(target - p) then
            return true
        end
        for _, stump in ipairs(stumps) do
            if game:Contact(stump, p) then
                return false
            end
        end
    end
end

local function project(v, axis)
    return floor((v.X * axis.X + v.Y * axis.Y + v.Z * axis.Z) / 4096)
end
local function draw()
    local view = player.View
    local right = view.rightAxis
    local down = view.downAxis
    local y = scaled(right * project(direction, right) + down * project(direction, down), -1)
    local x = Vector3.cross4096(y, view.forwardAxis)
    local tint = V(128, 128, 128)
    for i = 0, 2 do
        local offset = game:RotateY(V(0, 0, 4096), (angle + i * 1280) * 360 / 4096)
        local p = center + V(floor(offset.Z / 128), -64 * i, floor(offset.X / 128))
        game:DrawQuad({
            p + scaled(x + y, -128),
            p + scaled(x - y, 128),
            p + scaled(y - x, 128),
            p + scaled(x + y, 128),
            Owner = script,
            Section = i + 1,
            Color = tint,
            EndColor = tint,
            DepthOffset = -32,
            Image = script.Image.Value,
            V0 = 0,
            V1 = 1,
        })
    end
    angle = (angle + (returning and 128 or milling and 256 or 512)) % 4096
end

hive.Reset:connect(function()
    center = nil
end)
game.Tick:connect(function()
    local target = player.Character.Position
    local active = player.State == "Playing" and not player.IntroActive
    if not center then
        if active and Vector3.lengthInt(target - hive.Position) < script.ReleaseDistance.Value then
            center = hive.Position
            speed = 0
            angle = 0
            milling = nil
            returning = false
        end
        return
    end
    if returning then
        local d = hive.Position - center
        if math.max(math.abs(d.X), math.abs(d.Y), math.abs(d.Z)) < 128 then
            center = nil
            return
        end
        if speed < script.Speed.Value * 256 then
            speed = speed + 256
        end
        direction = Vector3.normal4096(d)
        local move = scaled(direction, floor(speed / 256))
        center = center + V(move.X, floor(direction.Y / 2048), move.Z)
        draw()
        return
    end
    if not active or (milling and milling > 60) then
        returning = true
        return
    end
    if milling then
        milling = milling + 1
        speed = speed < 512 and 0 or speed - 256
    else
        if speed < script.Speed.Value then
            speed = speed + 128
        end
        local d = target - center
        direction = Vector3.normal4096(V(d.X, 0, d.Z))
    end
    center = center + scaled(direction, floor(speed / 256))
    local stack = game:StackAt(center.X, center.Z)
    if stack and #stack > 0 then
        center = V(center.X, stack[#stack].Average, center.Z)
    end
    draw()
    if not milling and near(target - center) then
        player:Die("Flop")
        returning = true
        return
    end
    local visible = seesFrog(target)
    if visible then
        milling = nil
    elseif visible == false and not milling then
        milling = 0
    end
end)
