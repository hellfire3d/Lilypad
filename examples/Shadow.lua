-- FROG.C UpdateFrogEffects and EFFECTS.C UpdateEffects.
local frog = script.Parent
local player = game.Players.Player1
local V = Vector3.new
local floor = math.floor
local frames = {
    script.RestFrame.Value,
    script.TakeoffFrame.Value,
    script.RiseFrame.Value,
    script.PeakFrame.Value,
    script.RiseFrame.Value,
    script.TakeoffFrame.Value,
}
local function pose()
    local m = player.Motion
    if
        not frog.Visible
        or m.support
        or m.freeSlide
        or player.State == "Dying"
        or player.State == "Complete"
    then
        return
    end
    local j = m.jump
    if not j or j.mode == "Bounce" or player.State == "Rescued" then
        return frames[1]
    end
    if j.mode ~= "Land" then
        return
    end
    local duration = j.duration or (j.high and 15 or 6)
    local elapsed = floor((duration - j.left) * 6 / duration)
    return frames[math.max(0, math.min(5, elapsed)) + 1]
end

local function heading()
    local f = frog:WorldVector(V(0, 0, 4096))
    if math.abs(f.Z) > math.abs(f.X) then
        return f.Z > 0 and 0 or 2
    end
    return f.X > 0 and 1 or 3
end

-- At the join, interpolate the two edges independently. A ledge can
-- have two different heights at the same X,Z. Order is NW, NE, SW, SE.
local function edge(p, cell, axis, boundary, high)
    local h = cell.CornerHeights
    local a
    local b
    local t
    if axis == "Z" then
        a = high and 1 or 3
        b = high and 2 or 4
        t = p.X % 256
    else
        a = high and 4 or 3
        b = high and 2 or 1
        t = p.Z % 256
    end
    local y = h[a] + floor(t * (h[b] - h[a]) / 256)
    return axis == "Z" and V(p.X, y, boundary) or V(boundary, y, p.Z)
end

local function draw()
    local frame = pose()
    if not frame then
        return
    end
    local dir = heading()
    local function project(x, z)
        local p = frog.Position + game:RotateY(V(x, 0, z), dir * 90)
        local y, cell = game:HeightAt(p)
        if y then
            return V(p.X, y, p.Z), cell
        end
    end
    local w = script.HalfWidth.Value
    local a, front = project(-w, frame.Front)
    local b = project(w, frame.Front)
    local c, back = project(-w, frame.Back)
    local d = project(w, frame.Back)
    if not (a and b and c and d) then
        return
    end
    local function strip(i, p, q, r, s, v0, v1)
        game:DrawQuad({
            p,
            q,
            r,
            s,
            Image = frame.Image,
            Color = script.Tint.Value,
            Blend = "Subtract",
            Ground = true,
            DepthOffset = script.DepthOffset.Value,
            V0 = v0,
            V1 = v1,
            Owner = script,
            Section = dir * 3 + i,
        })
    end
    local axis = dir % 2 == 0 and "Z" or "X"
    if floor(a[axis] / 256) == floor(c[axis] / 256) then
        strip(0, a, b, c, d, 0, 1)
        return
    end
    local positive = a[axis] > c[axis]
    local boundary = floor(math.max(a[axis], c[axis]) / 256) * 256
    local split = (a[axis] - boundary) / (a[axis] - c[axis])
    local function join(p)
        return edge(p, front, axis, boundary, not positive)
    end
    local function tail(p)
        return edge(p, back, axis, boundary, positive)
    end
    strip(1, a, b, join(a), join(b), 0, split)
    strip(2, tail(c), tail(d), c, d, split, 1)
end
game.Tick:connect(draw)
