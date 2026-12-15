local game, meshes, Vector3, signal, paths, data, rotation, grid, animate, sprites = ...
local follow, preview, bezier, place, registered =
    paths(Vector3, data, game.Workspace, rotation, grid, game)
game.Bezier = bezier
local colliders = {}
local motionFields = {
    "Position",
    "Yaw",
    "Pitch",
    "Roll",
    "Animation",
    "AnimationTick",
    "Playing",
    "Looped",
    "ImageTick",
    "ImageStep",
    "AnimationPeriod",
    "AnimationPhase",
    "InterpolateAnimation",
    "BasisX",
    "BasisY",
    "BasisZ",
    "Path",
    "PathOffset",
    "Segment",
    "Distance",
    "Speed",
    "Backwards",
    "Repeat",
    "OneShot",
    "RunnerActive",
    "AlignToPath",
    "ProjectOnLand",
    "LocalAlign",
}

function game:StackAt(x, z)
    local row = grid[math.floor(x / 256)]
    return row and row[math.floor(z / 256)]
end

local function surfaceAt(cell, x, z)
    local h = cell.CornerHeights
    if not h then
        return cell.Height, 0, 0
    end
    local dx = x % 256
    local dz = z % 256
    local function lerp(d, y)
        return math.floor(d * y / 256)
    end
    if dz >= dx then
        return h[1] + lerp(dx, h[2] - h[1]) + lerp(256 - dz, h[3] - h[1]), h[2] - h[1], h[1] - h[3]
    end
    return h[4] + lerp(256 - dx, h[3] - h[4]) + lerp(dz, h[2] - h[4]), h[4] - h[3], h[2] - h[4]
end

-- GRID.C GetGridInfoFromWorldXZ samples the first layer, even under a bridge.
function game:GridInfoAt(x, z)
    local stack = self:StackAt(x, z)
    if not stack or not stack[1] then
        return
    end
    local y, dx, dz = surfaceAt(stack[1], x, z)
    return y, Vector3.normal4096(Vector3.new(256, dx, 0)), Vector3.normal4096(Vector3.new(0, dz, 256))
end

local movers = {}
local starts = {}
for _, item in ipairs(meshes) do
    movers[#movers + 1] = item
end
for _, item in ipairs(sprites) do
    item.Cut = 0
    if item.Path then
        movers[#movers + 1] = item
    end
end
for _, item in ipairs(movers) do
    item.Position = item.Position or Vector3.new(0, 0, 0)
    item.Scale = item.Scale or 1
    item.Tint = item.Tint or Vector3.new(128, 128, 128)
    rotation.bind(item)
    item.Visible = item.Visible ~= false
    item.Cut = 0
    item.Landed = signal()
    function item:BeginPathPose()
        if not self.Path or not self.PathPosition then
            return
        end
        place(self, false)
        self._projectNextTick = true
    end
    function item:Teleport(p)
        self.Position = p
        self.Cut = self.Cut + 1
    end
    local initial = {}
    for _, key in ipairs(motionFields) do
        initial[key] = rawget(item, key)
    end
    if item._editorIndex and item.Path then
        -- Remember the pose before follow normalizes out-of-range distances
        -- or changes the axes. LocalAlign depends on the original X axis.
        starts[item._editorIndex] = { initial = initial, axis = item.AxisX, name = item.Name }
    end
    item.Reset = signal()
    function item:ResetMotion()
        for _, key in ipairs(motionFields) do
            self[key] = initial[key]
        end
        self.AtEnd = false
        self.Turned = false
        self.PathEvent = nil
        self.Cut = self.Cut + 1
        self._yaw = nil
        rotation.update(self)
        if self.Path then
            follow(self, false)
        end
    end
    if item.Path then
        follow(item, false)
    end
    if item.BoundsOrigin and item.BoundsSize then
        colliders[#colliders + 1] = item
    end
end

local function advancePath(item)
    item.Turned = false
    item.PathEvent = nil
    item.PreviousPathPosition = item.PathPosition
    if item.Path then
        if item.RunnerActive ~= false then
            follow(item, true)
        elseif item._projectNextTick then
            place(item, true)
        end
    end
    item._projectNextTick = nil
end

-- PATH.C resets all affected runners before ENTITY.C recreates live
-- entities. Scripts can safely inspect another runner in a Reset callback.
game.Respawned:connect(function(_, reason)
    if reason == "Start" then
        return
    end
    local changed = {}
    for _, item in ipairs(movers) do
        if
            item.Parent
            and (
                reason == "Restart"
                or item.ResetOnRespawn
                or (reason == "Death" and item.ResetOnDeath)
                or (reason == "Checkpoint" and item.ResetOnCheckpoint)
            )
        then
            item:ResetMotion()
            changed[#changed + 1] = item
        end
    end
    for _, item in ipairs(changed) do
        item.Reset:fire(reason)
    end
    -- LevelEnd/LevelStart precede UpdatePathRunners. Respawn callbacks
    -- resume after this tick's path step, so replace that step only for
    -- the runners whose old positions were discarded by ResetMotion.
    if reason == "Death" or reason == "Checkpoint" then
        for _, item in ipairs(changed) do
            advancePath(item)
        end
    end
end)

-- GRID.C GetHeightFromWorldXYZ checks all layers, including water and
-- non-walkable squares. The two signed shifts round separately.
function game:HeightAt(p)
    local stack = self:StackAt(p.X, p.Z)
    if not stack or #stack == 0 then
        return
    end
    local cell
    local h
    for i = #stack, 1, -1 do
        cell = stack[i]
        h = cell.CornerHeights
        if not h or math.max(unpack(h)) >= p.Y then
            break
        end
    end
    return surfaceAt(cell, p.X, p.Z), cell
end

function game:GroundAt(x, z, y, up)
    local stack = self:StackAt(x, z)
    if not stack then
        return
    end
    local best
    for _, cell in ipairs(stack) do
        if math.floor(cell.Flags / 2048) % 2 == 1 and y >= cell.Average then
            return
        end
        local allowed = math.floor(cell.Flags / 512) % 2 == 1 and math.max(255, up) or up
        if
            cell.Flags % 2 == 1
            and cell.Height >= y - allowed
            and (not best or cell.Height < best.Height)
        then
            best = cell
        end
    end
    return best
end

-- PSX matrix coefficients are signed 12-bit fractions. Apply the shift
-- after the dot product, including for positions west of the origin.
local floor = math.floor
function game:RotateY(v, yaw)
    local a = math.rad(yaw)
    local c = floor(math.cos(a) * 4096 + 0.5)
    local s = floor(math.sin(a) * 4096 + 0.5)
    return Vector3.new(floor((c * v.X + s * v.Z) / 4096), v.Y, floor((c * v.Z - s * v.X) / 4096))
end

-- Kept for earlier levels with their own embedded controller.
function game:ContactAt(p)
    for _, item in ipairs(colliders) do
        if
            item.Parent
            and item.Visible
            and item.Scale > 0
            and item.Collision
            and item.Collision ~= "None"
        then
            local a = math.rad(item.Yaw)
            local c = math.cos(a)
            local s = math.sin(a)
            local dx = p.X - item.Position.X
            local dz = p.Z - item.Position.Z
            local x = (c * dx - s * dz) / item.Scale
            local z = (s * dx + c * dz) / item.Scale
            local origin = item.BoundsOrigin
            local size = item.BoundsSize
            local top = item.Position.Y + origin.Y * item.Scale
            local bottom = top + size.Y * item.Scale
            if
                x >= origin.X
                and x < origin.X + size.X
                and z >= origin.Z
                and z < origin.Z + size.Z
                and p.Y >= top - 256
                and p.Y <= bottom + 256
            then
                return item, x, z
            end
        end
    end
end
function game:PointOn(item, x, z)
    local a = math.rad(item.Yaw)
    local c = math.cos(a)
    local s = math.sin(a)
    return item.Position + Vector3.new(c * x + s * z, item.BoundsOrigin.Y, c * z - s * x) * item.Scale
end

local function advance()
    for _, item in ipairs(movers) do
        if item.Parent then
            advancePath(item)
            if item.ClassName == "MeshEntity" then
                animate(item)
            end
        end
    end
end
local function previewRiders(changes)
    local result = {}
    local edited = {}
    for segment in pairs(changes) do
        local path = segment.Parent
        if not edited[path] then
            local copy = {}
            for i, s in ipairs(registered[path]) do
                copy[i] = changes[s] or s
            end
            edited[path] = copy
        end
    end
    for index, start in pairs(starts) do
        local path = edited[start.initial.Path]
        if path then
            local item = { Name = start.name, Cut = 0 }
            for key, value in pairs(start.initial) do
                item[key] = value
            end
            rotation.bind(item)
            item.AxisX = start.axis
            follow(item, false, path)
            result[index] = item
        end
    end
    return result
end
return advance, preview, previewRiders
