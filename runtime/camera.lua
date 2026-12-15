-- MR_FRAME.C MRPointMatrixAtVector, MR_MATH.C MRGenerateMatrixFromZAxisAndZYPlane.
local game, Vector3 = ...
local camera = game.Workspace.Camera
local V = Vector3.new
local normal = Vector3.normal4096
local cross = Vector3.cross4096
local pose

function camera:LookAt(eye, target)
    local d = target - eye
    local h = math.sqrt(d.X * d.X + d.Z * d.Z)
    local distance = math.sqrt(h * h + d.Y * d.Y)
    assert(distance > 0 and distance < math.huge, "LookAt requires distinct finite points")
    self.Position = target
    self.Distance = distance
    self.Pitch = math.deg(math.atan2(d.Y, h))
    if h > 0 then
        self.Yaw = math.deg(math.atan2(d.X, d.Z))
    end
    local z = normal(d)
    local x = normal(V(z.Z, 0, -z.X))
    -- A vertical user-authored shot has no horizontal component.
    if x.X == 0 and x.Z == 0 then
        x = game:RotateY(V(4096, 0, 0), self.Yaw)
    end
    local y = cross(z, x)
    pose = {
        AxisX = x,
        AxisY = y,
        AxisZ = z,
        Direction = d,
        Yaw = self.Yaw,
        Pitch = self.Pitch,
        Distance = distance,
    }
    return x, y, z
end

-- The viewport transposes the camera matrix. MAPDISP.C transforms the
-- negative eye separately and truncates that translation to whole units.
local function project(p, axis)
    return (axis.X * p.X + axis.Y * p.Y + axis.Z * p.Z) / 4096
end
local function current()
    if not pose then
        return
    end
    if camera.Yaw ~= pose.Yaw or camera.Pitch ~= pose.Pitch or camera.Distance ~= pose.Distance then
        pose = nil
        return
    end
    local eye = camera.Position - pose.Direction
    pose.Eye = eye
    local function translate(axis)
        return math.floor(-project(eye, axis))
    end
    pose.Translation = V(translate(pose.AxisX), translate(pose.AxisY), translate(pose.AxisZ))
    return pose
end

-- Same centered 368 x 240 canvas and focal length as the world renderer.
function game:WorldToScreen(position)
    local view = current()
    local x
    local y
    local depth
    if view then
        local t = view.Translation
        x = project(position, view.AxisX) + t.X
        y = project(position, view.AxisY) + t.Y
        depth = project(position, view.AxisZ) + t.Z
    else
        local p = position - camera.Position
        local yaw = math.rad(camera.Yaw)
        local pitch = math.rad(camera.Pitch)
        x = p.X * math.cos(yaw) - p.Z * math.sin(yaw)
        local z = p.X * math.sin(yaw) + p.Z * math.cos(yaw)
        y = p.Y * math.cos(pitch) - z * math.sin(pitch)
        depth = camera.Distance + z * math.cos(pitch) + p.Y * math.sin(pitch)
    end
    if depth < 16 or depth > 65536 then
        return
    end
    return V(184 + 256 * x / depth, 120 + 256 * y / depth, depth)
end

function camera:WorldToViewportPoint(position)
    local p = game:WorldToScreen(position)
    if not p then
        return nil, false
    end
    local size = self.ViewportSize
    local x = size.X / 2 + (p.X - 184) * size.Y / 240
    local y = p.Y * size.Y / 240
    return V(x, y, p.Z), x >= 0 and x < size.X and y >= 0 and y < size.Y
end
return current
