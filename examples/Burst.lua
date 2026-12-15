-- ENTITY.C LiveEntityStartPolyPiecePop and EFFECTS.C CreateMeshPolyPieces.
local mesh = script.Parent
local V = Vector3.new
local floor = math.floor
local function integer(p)
    return V(floor(p.X), floor(p.Y), floor(p.Z))
end
local function pivot(face)
    local sum = face[1] + face[2] + face[3]
    if #face == 4 then
        return integer((sum + face[4]) * 0.25)
    end
    -- Triangles divide toward zero. Quads use an arithmetic right shift.
    local function third(n)
        return n < 0 and math.ceil(n / 3) or floor(n / 3)
    end
    return V(third(sum.X), third(sum.Y), third(sum.Z))
end

local function split()
    -- Use the first part cel even if the checkpoint is mid-animation.
    local faces = mesh:GetFaces("", 0)
    local lift = V(0, script.Lift.Value, 0)
    local speed = script.Speed.Value / 4096
    for _, face in ipairs(faces) do
        local origin = pivot(face)
        local offset = mesh:WorldVector(origin * mesh.Scale)
        face.position = mesh.Position + offset
        face.velocity = Vector3.normal4096(offset - lift) * speed
        for i = 1, #face do
            face[i] = face[i] - origin
        end
    end
    return faces
end

-- RenderPolyPiecePop combines spin, the owner's axes and shrink scale.
local function transform(angle, scale)
    local x, y, z = Vector3.rotationAxes(angle)
    local function column(v)
        return integer(integer((x * v.X + y * v.Y + z * v.Z) * (1 / 4096)) * scale) * (1 / 4096)
    end
    local a = column(mesh.AxisX)
    local b = column(mesh.AxisY)
    local c = column(mesh.AxisZ)
    return function(p)
        return a * p.X + b * p.Y + c * p.Z
    end
end

function mesh:BurstFaces()
    local faces = split()
    local angle = V(0, 0, 0)
    local spin = V(0, 0, 0)
    local gravity = V(0, script.Gravity.Value, 0)
    for left = math.max(1, script.Duration.Value) - 1, 0, -1 do
        wait(1)
        if left == 0 then
            return
        end
        angle = angle + spin
        spin = spin + script.AngularAcceleration.Value
        local scale = math.min(script.MaxScale.Value, left / math.max(1, script.ShrinkTicks.Value))
        local rotate = transform(angle, scale * self.Scale)
        local foreground = script.Foreground.Value
        local owner = script.Interpolate.Value and script
        -- addPrim prepends each polygon to the same ordering table slot.
        for i = #faces, 1, -1 do
            local face = faces[i]
            face.velocity = face.velocity + gravity
            face.position = face.position + face.velocity
            local origin = integer(face.position)
            local q = {
                Color = face.Colors[1],
                Image = face.Image,
                UV = face.UV,
                Foreground = foreground,
                Owner = owner,
                Section = i,
            }
            for j = 1, #face do
                q[j] = origin + rotate(face[j])
            end
            game:DrawQuad(q)
        end
    end
end
